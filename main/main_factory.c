#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include <esp_err.h>

#include "init_utils.h"

#include "config_page.h"
#include "configuration.h"
#include "ota_updater.h"
#include "wifi_utils_sntp.h"
#include "wifi_utils_softap.h"
#include "wifi_utils_sta.h"

static const char *TAG = "factory_main";

void app_main(void) {
  // Initialize storage
  initialize_nvs();

  load_configuration();

  // Create Event Loop
  ESP_ERROR_CHECK(esp_event_loop_create_default());

  // Initialize Wifi
  ESP_ERROR_CHECK(esp_netif_init());

  // Start SoftAP and serve configuration page
  wifi_init_softap();
  dhcp_set_captiveportal_url();
  ESP_ERROR_CHECK(serve_config_page(xTaskGetCurrentTaskHandle()));

  bool submitted = false;
  if (configuration.network.valid_bits ==
      (NETWORK_WIFI_VALID_BIT | NETWORK_MQTT_VALID_BIT)) {
    // if config valid wait for one minute and check if somebody connected to
    // the ap
    const TickType_t wait_time = pdMS_TO_TICKS(60 * 1000);
    submitted = ulTaskNotifyTake(pdTRUE, wait_time) > 0;
  }

  if (!submitted && (configuration.network.valid_bits !=
                         (NETWORK_WIFI_VALID_BIT | NETWORK_MQTT_VALID_BIT) ||
                     get_wifi_softap_connections() > 0)) {
    // wait indefinitely for configuration
    ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
  }

  // Waiting here means we got configured.
  ESP_LOGI(TAG, "Configuration received. Starting WiFi in STA mode.");
  vTaskDelay(pdMS_TO_TICKS(10 * 1e3));

  // if configured destroy soft ap and start sta
  ESP_ERROR_CHECK(stop_config_page());
  destroy_softap();

  wifi_utils_init();
  esp_err_t wifi_error = wifi_utils_connect_wifi_blocking(
      pdMS_TO_TICKS(WIFI_CONNECTION_TIMEOUT_MS));
  if (wifi_error != ESP_OK) {
    configuration.network.valid_bits &= ~NETWORK_WIFI_VALID_BIT;
    ESP_LOGE(TAG, "Could not connect to WiFi. Restarting...");
    esp_restart();
  }
  wifi_utils_init_clock((uint64_t)CONFIG_WIFI_SNTP_INIT_WAIT_TIME_MS *
                        configTICK_RATE_HZ / 1000);

  // run ota updater task
  initialize_ota_updater();
  xTaskCreate(ota_updater_task, "ota_updater_task", 1024 * 8, NULL, 5, NULL);
}
