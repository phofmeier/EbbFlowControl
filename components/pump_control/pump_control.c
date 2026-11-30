#include "pump_control.h"

#include "cJSON.h"
#include "configuration.h"
#include "data_logging.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "pump_schedule.h"
#include "sdkconfig.h"
#include "state.h"
#include "wifi_utils_sntp.h"
#include <math.h>
#include <stdio.h>
#include <sys/time.h>
#include <time.h>

// Bitmask to change the configuration for the gpio pin
#define PUMP_GPIO_BITMASK (1ULL << CONFIG_PUMP_GPIO_OUTPUT_PIN)

static const char *TAG = "pump_control";

/**
 * @brief Stop pumping
 *
 */
void stop_pump() {
  gpio_set_level(CONFIG_PUMP_GPIO_OUTPUT_PIN, 1);
  set_pump_on(0);
  add_pump_data_item(false);
}

/**
 * @brief Start pumping
 *
 */
void start_pump() {
  gpio_set_level(CONFIG_PUMP_GPIO_OUTPUT_PIN, 0);
  set_pump_on(1);
  add_pump_data_item(true);
}

/**
 * @brief Configure the GPIO output for the pump
 *
 */
void configure_pump_output() {
  // zero-initialize the config structure.
  static const gpio_config_t io_conf = {
      // disable interrupt
      .intr_type = GPIO_INTR_DISABLE,
      // set as output mode
      .mode = GPIO_MODE_OUTPUT,
      // bit mask of the pins that you want to set,e.g.GPIO18/19
      .pin_bit_mask = PUMP_GPIO_BITMASK,
      // disable pull-down mode
      .pull_down_en = 0,
      // disable pull-up mode
      .pull_up_en = 0,
  };

  // configure GPIO with the given settings
  ESP_ERROR_CHECK(gpio_config(&io_conf));
  gpio_set_level(CONFIG_PUMP_GPIO_OUTPUT_PIN, 1);
}

static struct tm get_local_time(time_t now) {
  struct tm timeinfo;
  localtime_r(&now, &timeinfo);

  return timeinfo;
}

static time_t read_schedule_clock(bool *synchronized) {
  *synchronized = wifi_utils_clock_is_synchronized();
  const time_t now = time(NULL);
  if (!*synchronized && wifi_utils_clock_is_synchronized()) {
    *synchronized = true;
    return time(NULL);
  }
  return now;
}

/* Dimensions of the buffer that the task being created will use as its stack.
   NOTE: This is the number of words the stack will hold, not the number of
   bytes. For example, if each stack item is 32-bits, and this is set to 100,
   then 400 bytes (100 * 32-bits) will be allocated. */
#define STACK_SIZE 1800

/* Structure that will hold the TCB of the task being created. */

static StaticTask_t xTaskBuffer;

/* Buffer that the task being created will use as its stack. Note this is
   an array of StackType_t variables. The size of StackType_t is dependent on
   the RTOS port. */
static StackType_t xStack[STACK_SIZE];

/**
 * @brief Enum with the current state of the pump controller.
 *
 */
enum State {
  PUMPING, // Currently pumping
  WAITING, // Waiting for next pump cycle
};

void pump_control_task(void *pvParameters) {
  bool was_synchronized;
  time_t last_wall_time = read_schedule_clock(&was_synchronized);
  int64_t last_schedule_check_us = esp_timer_get_time();
  const struct tm startup_time = get_local_time(last_wall_time);
  static struct pump_schedule_state schedule_state;
  pump_schedule_init(&schedule_state, &startup_time);
  static enum State state = WAITING;
  stop_pump();
  int64_t pumping_start_us = 0;

  for (;;) {
    ESP_LOGD(TAG, "Stack high water mark %d",
             uxTaskGetStackHighWaterMark(NULL));
    const struct pump_cycle_configuration_t schedule_config =
        get_schedule_configuration().pump_cycles;
    switch (state) {
    case PUMPING: {
      const int64_t elapsed_us = esp_timer_get_time() - pumping_start_us;
      const int64_t remaining_us =
          schedule_config.pump_time_s * 1000000LL - elapsed_us;
      if (remaining_us <= 0) {
        stop_pump();
        state = WAITING;
        ESP_LOGI(TAG, "Stop pump");
      } else {
        const TickType_t wait_ticks =
            (remaining_us * configTICK_RATE_HZ + 999999) / 1000000;
        ulTaskNotifyTake(pdTRUE, wait_ticks);
      }
      break;
    }

    case WAITING: {
      bool synchronized;
      const time_t now = read_schedule_clock(&synchronized);
      const int64_t now_us = esp_timer_get_time();
      const struct tm local_time = get_local_time(now);
      const double wall_change_s = difftime(now, last_wall_time);
      const double elapsed_s = (now_us - last_schedule_check_us) / 1000000.0;
      if (synchronized && !was_synchronized) {
        // Provisional dates don't constrain the real schedule.
        pump_schedule_init(&schedule_state, &local_time);
      } else if (fabs(wall_change_s - elapsed_s) > 60.0) {
        pump_schedule_skip_elapsed(&schedule_state, &local_time);
      }
      was_synchronized = synchronized;
      last_wall_time = now;
      last_schedule_check_us = now_us;
      const unsigned short nr_pump_cycles = schedule_config.nr_pump_cycles;
      const unsigned short *times_minutes_per_day =
          schedule_config.times_minutes_per_day;
      const struct pump_schedule_result schedule = pump_schedule_evaluate(
          &schedule_state, times_minutes_per_day, nr_pump_cycles, &local_time);
      if (schedule.due_cycle_index >= 0) {
        state = PUMPING;
        pumping_start_us = esp_timer_get_time();
        start_pump();
        ESP_LOGI(TAG, "Start pump, curr_min=%i, i=%i, scheduled_min=%i",
                 local_time.tm_hour * 60 + local_time.tm_min,
                 schedule.due_cycle_index,
                 times_minutes_per_day[schedule.due_cycle_index]);
      } else {
        const int minutes_to_next_start =
            floor(schedule.minutes_to_next_start * 0.9);
        ESP_LOGD(TAG, "Wait for next start for %i min", minutes_to_next_start);
        // Wait for minimum 10 second
        ulTaskNotifyTake(
            pdTRUE, pdMS_TO_TICKS((minutes_to_next_start * 60 + 10) * 1e3));
      }
      break;
    }
    }
  }
}

TaskHandle_t create_pump_control_task() {
  // initialize GPIO
  configure_pump_output();

  // Static task without dynamic memory allocation
  TaskHandle_t task_handle = xTaskCreateStatic(
      pump_control_task, "PumpControl", /* Task Name */
      STACK_SIZE,           /* Number of indexes in the xStack array. */
      NULL,                 /* No Parameter */
      tskIDLE_PRIORITY + 2, /* Priority at which the task is created. */
      xStack,               /* Array to use as the task's stack. */
      &xTaskBuffer);        /* Variable to hold the task's data structure. */
  return task_handle;
}
