#ifndef COMPONENTS_WIFI_UTILS_INCLUDE_WIFI_UTILS_STA
#define COMPONENTS_WIFI_UTILS_INCLUDE_WIFI_UTILS_STA

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define WIFI_CONNECTION_TIMEOUT_MS 60000

/**
 * @brief Initialize the wifi and connect to the defined network.
 *
 */
void wifi_utils_init(void);

/**
 * @brief Get the wifi connection strength.
 *
 * @param rssi_level output of the rssi_level of the wifi connection
 *
 * @return ESP_OK: succeed - ESP_ERR_INVALID_ARG: invalid argument - ESP_FAIL:
 * failed
 */
esp_err_t wifi_utils_get_connection_strength(int *rssi_level);

/**
 * @brief Connect to the WiFi network.
 *
 */
void wifi_utils_connect();

/**
 * @brief Connect to Wi-Fi and wait up to timeout ticks for an IP address.
 *
 * @return ESP_OK on connection, ESP_FAIL on failure, or ESP_ERR_TIMEOUT.
 */
esp_err_t wifi_utils_connect_wifi_blocking(TickType_t timeout);

/**
 * @brief Task to check WiFi connection and retry if it fails.
 *
 * @param pvParameters Task parameters (unused)
 */
void wifi_utils_check_connection_task(void *pvParameters);

/**
 * @brief Create the task to check the wifi connection and retry if it fails.
 *
 * @return TaskHandle_t handle to the created task
 */
TaskHandle_t wifi_utils_create_connection_checker_task();

#endif /* COMPONENTS_WIFI_UTILS_INCLUDE_WIFI_UTILS_STA */
