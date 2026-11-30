#ifndef COMPONENTS_CONFIGURATION_INCLUDE_CONFIGURATION
#define COMPONENTS_CONFIGURATION_INCLUDE_CONFIGURATION

#include "cJSON.h"
#include "esp_bit_defs.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include <stddef.h>

/**
 * @brief Configuration struct for the pump cycles.
 *
 */
struct pump_cycle_configuration_t {
  unsigned short pump_time_s;    // seconds the pump is on.
  unsigned short nr_pump_cycles; // number of pump cycles per day
  unsigned short times_minutes_per_day
      [CONFIG_MAX_NUMBER_PUMP_CYCLES_PER_DAY]; // time in minutes of the day to
                                               // start the pump
};

#define WIFI_SSID_MAX_LENGTH 32
#define WIFI_PASSWORD_MAX_LENGTH 64
#define MQTT_BROKER_MAX_LENGTH 128
#define MQTT_USERNAME_MAX_LENGTH 64
#define MQTT_PASSWORD_MAX_LENGTH 64

#define NETWORK_WIFI_VALID_BIT BIT0
#define NETWORK_MQTT_VALID_BIT BIT1

struct network_configuration_t {
  char ssid[WIFI_SSID_MAX_LENGTH];              // SSID of WiFi network
  char password[WIFI_PASSWORD_MAX_LENGTH];      // Password of WiFi network
  char mqtt_broker[MQTT_BROKER_MAX_LENGTH];     // MQTT broker address
  char mqtt_username[MQTT_USERNAME_MAX_LENGTH]; // MQTT username
  char mqtt_password[MQTT_PASSWORD_MAX_LENGTH]; // MQTT password
  uint8_t valid_bits;                           // is the config valid
};

#define LIGHT_CHANGES_MAX_NUMBER 10

struct light_configuration_t {
  uint8_t nr_light_changes;
  uint16_t times_min_per_day[LIGHT_CHANGES_MAX_NUMBER];
  uint16_t intensity[LIGHT_CHANGES_MAX_NUMBER];
  uint8_t rise_time_min[LIGHT_CHANGES_MAX_NUMBER];
};

struct schedule_configuration_t {
  struct pump_cycle_configuration_t pump_cycles;
  struct light_configuration_t light;
};

/* Return a consistent copy for use by control tasks. */
struct schedule_configuration_t get_schedule_configuration(void);

/**
 * @brief Define the global configuration of the application.
 *
 */
struct configuration_t {
  unsigned char id;
  struct pump_cycle_configuration_t pump_cycles;
  struct network_configuration_t network;
  struct light_configuration_t light;
};

/**
 * @brief Declaration of the global configuration
 *
 */
extern struct configuration_t configuration;

/**
 * @brief Load the configuration from the persistent storage if available.
 *
 */
void load_configuration();

/**
 * @brief Save the current configuration to the persistent storage.
 *
 */
void save_configuration();

/**
 * @brief Set the configuration from a json string.
 *
 * All keys which are present in the json object are used to override the
 * current config. If a config value has no corresponding key in the json file
 * the old value is not changed.
 *
 * @param json pointer to the json string
 * @param json_length length of the json string
 */
void set_config_from_json(const char *json, size_t json_length);

/**
 * @brief Get the current config as json object.
 *
 * The json object is owned by the caller and needs to be deleted afterwards.
 *
 * @return cJSON* Pointer to a new json object
 */
cJSON *get_config_as_json();

/**
 * @brief handle all callbacks after the configuration changed.
 *
 */
void handle_new_configuration_callbacks();

/**
 * @brief Add a task handle which is notified by `xTaskNotifyGive` when the
 * configuration is changed.
 *
 * @param task the task handle of the task to notify
 * @return esp_err_t `ESP_ERR_NO_MEM` if more than
 * `CONFIG_MAX_NUMBER_TASK_TO_NOTIFY` are tried to be added else ESP_OK
 */
esp_err_t add_notify_for_new_config(TaskHandle_t task);

#endif /* COMPONENTS_CONFIGURATION_INCLUDE_CONFIGURATION */
