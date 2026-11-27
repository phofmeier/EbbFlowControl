#include "pump_control.h"

#include "cJSON.h"
#include "configuration.h"
#include "data_logging.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "pump_schedule.h"
#include "sdkconfig.h"
#include "state.h"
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
  add_pump_data_item(false);
  set_pump_on(0);
}

/**
 * @brief Start pumping
 *
 */
void start_pump() {
  gpio_set_level(CONFIG_PUMP_GPIO_OUTPUT_PIN, 0);
  add_pump_data_item(true);
  set_pump_on(1);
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

static struct tm get_current_local_time(void) {
  // set timezone
  setenv("TZ", CONFIG_LOCAL_TIME_ZONE, 1);
  tzset();

  // get local time
  time_t now;
  time(&now);
  struct tm timeinfo;
  localtime_r(&now, &timeinfo);

  return timeinfo;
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
  // setup task
  const struct tm startup_time = get_current_local_time();
  struct pump_schedule_state schedule_state = pump_schedule_init(&startup_time);
  static enum State state = WAITING;
  stop_pump();
  static time_t pumping_start_time;
  static time_t now;

  for (;;) {
    ESP_LOGD(TAG, "Stack high water mark %d",
             uxTaskGetStackHighWaterMark(NULL));
    switch (state) {
    case PUMPING: {
      time(&now);
      const double time_diff_s = difftime(now, pumping_start_time);
      if (time_diff_s >= configuration.pump_cycles.pump_time_s) {
        stop_pump();
        state = WAITING;
        ESP_LOGI(TAG, "Stop pump");
      } else {
        // wait for stop
        const int wait_time_s =
            floor((configuration.pump_cycles.pump_time_s - time_diff_s) * 0.9);
        ESP_LOGD(TAG, "Wait for stop for %i s", wait_time_s);
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(wait_time_s * 1e3 + 100));
      }
      break;
    }

    case WAITING: {
      const struct tm local_time = get_current_local_time();
      const unsigned short nr_pump_cycles =
          configuration.pump_cycles.nr_pump_cycles;
      const unsigned short *times_minutes_per_day =
          configuration.pump_cycles.times_minutes_per_day;
      const struct pump_schedule_result schedule = pump_schedule_evaluate(
          &schedule_state, times_minutes_per_day, nr_pump_cycles, &local_time);
      if (schedule.due_cycle_index >= 0) {
        state = PUMPING;
        time(&pumping_start_time);
        start_pump();
        ESP_LOGI(TAG, "Start pump, curr_min=%i, i=%i, conf=%i",
                 local_time.tm_hour * 60 + local_time.tm_min,
                 schedule.due_cycle_index, schedule_state.last_run_minute);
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
