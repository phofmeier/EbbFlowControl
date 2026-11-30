#include "esp_event.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "freertos/FreeRTOS.h"
#include <esp_err.h>
#include <stdatomic.h>

#include "init_utils.h"

#include "configuration.h"
#include "data_logging.h"
#include "level_sensor.h"
#include "light_control.h"
#include "mqtt5_connection.h"
#include "ota_scheduler.h"
#include "ota_updater.h"
#include "pump_control.h"
#include "state.h"
#include "wifi_utils_sntp.h"
#include "wifi_utils_sta.h"

struct control_tasks {
  TaskHandle_t pump;
  TaskHandle_t light;
  atomic_bool light_used_provisional_time;
};

static void wake_control_tasks(struct control_tasks *tasks) {
  xTaskNotifyGive(tasks->pump);
  if (atomic_exchange(&tasks->light_used_provisional_time, false)) {
    xTaskNotifyGive(tasks->light);
  }
}

static void wake_controls_on_time_sync(void *context, esp_event_base_t base,
                                       int32_t id, void *event_data) {
  wake_control_tasks(context);
}

void app_main(void) {
  // Configure GPIOS
  configure_pump_output();
  initialize_light_control();
  level_sensor_init();

  // Initialize storage
  initialize_nvs();
  initialize_spiffs_storage();

  load_configuration();

  ESP_ERROR_CHECK(esp_event_loop_create_default());
  ESP_ERROR_CHECK(esp_netif_init());
  wifi_utils_init();

  const TickType_t startup_budget =
      (uint64_t)CONFIG_WIFI_SNTP_INIT_WAIT_TIME_MS * configTICK_RATE_HZ / 1000;
  const TickType_t started_at = xTaskGetTickCount();
  const esp_err_t wifi_result =
      wifi_utils_connect_wifi_blocking(startup_budget);
  const TickType_t elapsed = xTaskGetTickCount() - started_at;
  const TickType_t sntp_budget =
      wifi_result == ESP_OK && elapsed < startup_budget
          ? startup_budget - elapsed
          : 0;
  const bool clock_synchronized = wifi_utils_init_clock(sntp_budget);

  data_logging_init();
  create_data_logging_task();
  static struct control_tasks tasks;
  tasks.pump = create_pump_control_task();
  tasks.light = create_light_control_task();
  ESP_ERROR_CHECK(add_notify_for_new_config(tasks.pump));
  ESP_ERROR_CHECK(add_notify_for_new_config(tasks.light));
  ESP_ERROR_CHECK(add_notify_for_state_change(create_level_sensor_task()));

  atomic_store(&tasks.light_used_provisional_time, !clock_synchronized);
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      esp_event_handler_register(NETIF_SNTP_EVENT, NETIF_SNTP_TIME_SYNC,
                                 wake_controls_on_time_sync, &tasks));
  // The first sync may already have occurred while the tasks started.
  if (!clock_synchronized && esp_netif_sntp_sync_wait(0) == ESP_OK) {
    wake_control_tasks(&tasks);
  }
  wifi_utils_create_connection_checker_task();

  // MQTT Setup
  mqtt5_create_connection_checker_task();
  // Might wait up to 24 hours for the first update.
  create_ota_scheduler_task();

  // Mark config as valid after successful wifi and mqtt connection

  // After running for 25 hours without any errors we can mark it valid.
  const TickType_t one_hour_ticks = pdMS_TO_TICKS(60ULL * 60ULL * 1000ULL);
  for (int i = 0; i < 25; i++) {
    vTaskDelay(one_hour_ticks);
  }

  while (configuration.network.valid_bits !=
         (NETWORK_WIFI_VALID_BIT | NETWORK_MQTT_VALID_BIT)) {
    vTaskDelay(pdMS_TO_TICKS(1000 * 60 * 60)); // check every hour
  }
  mark_running_app_version_valid();
}
