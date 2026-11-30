#include "configuration.h"
#include "esp_err.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include <stdio.h>

// Define names which are used for the persistent storage
#define CONFIG_STORAGE_NAMESPACE "EFCConf"
#define CONFIG_ID_NAME "id"
#define CONFIG_PUMP_CYCLES_PUMP_TIME_S_NAME "PcPts"
#define CONFIG_PUMP_CYCLES_NR_PUMP_CYCLES_NAME "PcNpc"
#define CONFIG_PUMP_CYCLES_TIMES_MINUTES_PER_DAY_NAME "PcTmpd"
#define CONFIG_WIFI_SSID_NAME "NetSsid"
#define CONFIG_WIFI_PASSWORD_NAME "NetPass"
#define CONFIG_MQTT_BROKER_NAME "NetMqttB"
#define CONFIG_MQTT_USERNAME_NAME "NetMqttU"
#define CONFIG_MQTT_PASSWORD_NAME "NetMqttP"
#define CONFIG_NETWORK_CONFIG_VALID_NAME "NetConfV"

#define CONFIG_LIGHT_NR_LIGHT_CHANGES_NAME "LcNrLc"
#define CONFIG_LIGHT_TIMES_MIN_PER_DAY_NAME "LcTmpd"
#define CONFIG_LIGHT_INTENSITY_NAME "LcInt"
#define CONFIG_LIGHT_RISE_TIME_MIN_NAME "LcRtm"
// Maximum number of task to be notified if the config changes
#define CONFIG_MAX_NUMBER_TASK_TO_NOTIFY 20

static const char *TAG = "Config";

// Initial configuration
struct configuration_t configuration = {
    .id = CONFIG_DEVICE_ID,
    .pump_cycles =
        {
            .pump_time_s = 120,
            .nr_pump_cycles = 3,
            .times_minutes_per_day = {6 * 60, 12 * 60, 20 * 60},
        },
    .network =
        {
            .ssid = CONFIG_WIFI_SSID,
            .password = CONFIG_WIFI_PASSWORD,
            .mqtt_broker = CONFIG_MQTT_BROKER_URI,
            .mqtt_username = CONFIG_MQTT_USERNAME,
            .mqtt_password = CONFIG_MQTT_PASSWORD,
            .valid_bits = 0x00,
        },
    .light = {.nr_light_changes = 2,
              .times_min_per_day = {6 * 60, 17 * 60},
              .intensity = {0x3FFF, 0x0000},
              .rise_time_min = {60, 60}},
};

static portMUX_TYPE schedule_lock = portMUX_INITIALIZER_UNLOCKED;

struct schedule_configuration_t get_schedule_configuration(void) {
  portENTER_CRITICAL(&schedule_lock);
  const struct schedule_configuration_t schedules = {
      .pump_cycles = configuration.pump_cycles, .light = configuration.light};
  portEXIT_CRITICAL(&schedule_lock);
  return schedules;
}

// Array containing all task handles which need to be notified
static TaskHandle_t tasks_to_notify[CONFIG_MAX_NUMBER_TASK_TO_NOTIFY];
// Number of task handles in the array.
static uint16_t nr_task_to_notify = 0;

void load_configuration() {
  ESP_LOGI(TAG, "Load Configuration");
  nvs_handle_t my_handle;
  esp_err_t err = nvs_open(CONFIG_STORAGE_NAMESPACE, NVS_READONLY, &my_handle);

  if (err == ESP_ERR_NVS_NOT_FOUND) {
    ESP_LOGI(TAG, "No config saved. save initial config");
    save_configuration();
    return;
  }
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "nvs_open failed: %s", esp_err_to_name(err));
    return;
  }
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_get_u8(my_handle, CONFIG_ID_NAME, &configuration.id));
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_get_u16(my_handle, CONFIG_PUMP_CYCLES_PUMP_TIME_S_NAME,
                  &configuration.pump_cycles.pump_time_s));
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_get_u16(my_handle, CONFIG_PUMP_CYCLES_NR_PUMP_CYCLES_NAME,
                  &configuration.pump_cycles.nr_pump_cycles));

  size_t size = sizeof(configuration.pump_cycles.times_minutes_per_day);
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_get_blob(my_handle, CONFIG_PUMP_CYCLES_TIMES_MINUTES_PER_DAY_NAME,
                   configuration.pump_cycles.times_minutes_per_day, &size));

  // Load network configuration
  size_t wifi_ssid_length = sizeof(configuration.network.ssid);
  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_get_str(my_handle, CONFIG_WIFI_SSID_NAME,
                                            configuration.network.ssid,
                                            &wifi_ssid_length));
  size_t wifi_password_length = sizeof(configuration.network.password);
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_get_str(my_handle, CONFIG_WIFI_PASSWORD_NAME,
                  configuration.network.password, &wifi_password_length));
  size_t mqtt_broker_length = sizeof(configuration.network.mqtt_broker);
  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_get_str(my_handle, CONFIG_MQTT_BROKER_NAME,
                                            configuration.network.mqtt_broker,
                                            &mqtt_broker_length));
  size_t mqtt_username_length = sizeof(configuration.network.mqtt_username);
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_get_str(my_handle, CONFIG_MQTT_USERNAME_NAME,
                  configuration.network.mqtt_username, &mqtt_username_length));
  size_t mqtt_password_length = sizeof(configuration.network.mqtt_password);
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_get_str(my_handle, CONFIG_MQTT_PASSWORD_NAME,
                  configuration.network.mqtt_password, &mqtt_password_length));
  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_get_u8(my_handle,
                                           CONFIG_NETWORK_CONFIG_VALID_NAME,
                                           &configuration.network.valid_bits));

  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_get_u8(my_handle, CONFIG_LIGHT_NR_LIGHT_CHANGES_NAME,
                 &configuration.light.nr_light_changes));
  size_t light_times_min_per_day_length =
      sizeof(configuration.light.times_min_per_day);
  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_get_blob(
      my_handle, CONFIG_LIGHT_TIMES_MIN_PER_DAY_NAME,
      configuration.light.times_min_per_day, &light_times_min_per_day_length));
  size_t light_intensity_length = sizeof(configuration.light.intensity);
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_get_blob(my_handle, CONFIG_LIGHT_INTENSITY_NAME,
                   configuration.light.intensity, &light_intensity_length));
  size_t light_rise_time_min_length = sizeof(configuration.light.rise_time_min);
  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_get_blob(
      my_handle, CONFIG_LIGHT_RISE_TIME_MIN_NAME,
      configuration.light.rise_time_min, &light_rise_time_min_length));

  nvs_close(my_handle);
}

void save_configuration() {
  const struct schedule_configuration_t schedules =
      get_schedule_configuration();
  ESP_LOGI(TAG, "Save Configuration");
  nvs_handle_t my_handle;
  ESP_ERROR_CHECK(
      nvs_open(CONFIG_STORAGE_NAMESPACE, NVS_READWRITE, &my_handle));

  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_set_u8(my_handle, CONFIG_ID_NAME, configuration.id));

  // Pump cycles
  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_set_u16(my_handle,
                                            CONFIG_PUMP_CYCLES_PUMP_TIME_S_NAME,
                                            schedules.pump_cycles.pump_time_s));
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_set_u16(my_handle, CONFIG_PUMP_CYCLES_NR_PUMP_CYCLES_NAME,
                  schedules.pump_cycles.nr_pump_cycles));

  size_t size = sizeof(schedules.pump_cycles.times_minutes_per_day);
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_set_blob(my_handle, CONFIG_PUMP_CYCLES_TIMES_MINUTES_PER_DAY_NAME,
                   schedules.pump_cycles.times_minutes_per_day, size));

  // Network configuration
  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_set_str(my_handle, CONFIG_WIFI_SSID_NAME,
                                            configuration.network.ssid));
  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_set_str(
      my_handle, CONFIG_WIFI_PASSWORD_NAME, configuration.network.password));
  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_set_str(my_handle, CONFIG_MQTT_BROKER_NAME,
                                            configuration.network.mqtt_broker));
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_set_str(my_handle, CONFIG_MQTT_USERNAME_NAME,
                  configuration.network.mqtt_username));
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_set_str(my_handle, CONFIG_MQTT_PASSWORD_NAME,
                  configuration.network.mqtt_password));
  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_set_u8(my_handle,
                                           CONFIG_NETWORK_CONFIG_VALID_NAME,
                                           configuration.network.valid_bits));

  // Light configuration
  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_set_u8(my_handle,
                                           CONFIG_LIGHT_NR_LIGHT_CHANGES_NAME,
                                           schedules.light.nr_light_changes));
  size_t light_times_min_per_day_length =
      sizeof(schedules.light.times_min_per_day);
  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_set_blob(
      my_handle, CONFIG_LIGHT_TIMES_MIN_PER_DAY_NAME,
      schedules.light.times_min_per_day, light_times_min_per_day_length));
  size_t light_intensity_length = sizeof(schedules.light.intensity);
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_set_blob(my_handle, CONFIG_LIGHT_INTENSITY_NAME,
                   schedules.light.intensity, light_intensity_length));
  size_t light_rise_time_min_length = sizeof(schedules.light.rise_time_min);
  ESP_ERROR_CHECK_WITHOUT_ABORT(
      nvs_set_blob(my_handle, CONFIG_LIGHT_RISE_TIME_MIN_NAME,
                   schedules.light.rise_time_min, light_rise_time_min_length));

  ESP_ERROR_CHECK_WITHOUT_ABORT(nvs_commit(my_handle));
  nvs_close(my_handle);
}

static bool is_uint_in_range(const cJSON *item, int max) {
  return cJSON_IsNumber(item) && item->valueint >= 0 && item->valueint <= max &&
         item->valuedouble == item->valueint;
}

static bool read_schedule_minutes(const cJSON *times, int count,
                                  unsigned short *minutes) {
  if (!cJSON_IsArray(times) || cJSON_GetArraySize(times) != count) {
    return false;
  }
  for (int i = 0; i < count; i++) {
    const cJSON *time = cJSON_GetArrayItem(times, i);
    if (!is_uint_in_range(time, 1439) ||
        (i > 0 && time->valueint <= minutes[i - 1])) {
      return false;
    }
    minutes[i] = time->valueint;
  }
  return true;
}

static bool read_pump_schedule(const cJSON *object,
                               struct pump_cycle_configuration_t *pump) {
  if (!cJSON_IsObject(object)) {
    return false;
  }

  const cJSON *duration = cJSON_GetObjectItem(object, "pump_time_s");
  if (duration) {
    if (!is_uint_in_range(duration, UINT16_MAX)) {
      return false;
    }
    pump->pump_time_s = duration->valueint;
  }

  const cJSON *count = cJSON_GetObjectItem(object, "nr_pump_cycles");
  const cJSON *times = cJSON_GetObjectItem(object, "times_minutes_per_day");
  if (count || times) {
    if (!is_uint_in_range(count, CONFIG_MAX_NUMBER_PUMP_CYCLES_PER_DAY) ||
        !read_schedule_minutes(times, count->valueint,
                               pump->times_minutes_per_day)) {
      return false;
    }
    pump->nr_pump_cycles = count->valueint;
  }
  return true;
}

static bool read_light_schedule(const cJSON *object,
                                struct light_configuration_t *light) {
  if (!cJSON_IsObject(object)) {
    return false;
  }

  const cJSON *count = cJSON_GetObjectItem(object, "nr_light_changes");
  const cJSON *times = cJSON_GetObjectItem(object, "times_min_per_day");
  const cJSON *intensities = cJSON_GetObjectItem(object, "intensity");
  const cJSON *rise_times = cJSON_GetObjectItem(object, "rise_time_min");
  if (!is_uint_in_range(count, LIGHT_CHANGES_MAX_NUMBER) ||
      !read_schedule_minutes(times, count->valueint,
                             light->times_min_per_day) ||
      !cJSON_IsArray(intensities) ||
      cJSON_GetArraySize(intensities) != count->valueint ||
      !cJSON_IsArray(rise_times) ||
      cJSON_GetArraySize(rise_times) != count->valueint) {
    return false;
  }

  for (int i = 0; i < count->valueint; i++) {
    const cJSON *intensity = cJSON_GetArrayItem(intensities, i);
    const cJSON *rise_time = cJSON_GetArrayItem(rise_times, i);
    if (!is_uint_in_range(intensity, 32767) ||
        !is_uint_in_range(rise_time, UINT8_MAX)) {
      return false;
    }
    light->intensity[i] = intensity->valueint;
    light->rise_time_min[i] = rise_time->valueint;
  }
  light->nr_light_changes = count->valueint;
  return true;
}

void set_config_from_json(const char *json, size_t json_length) {
  cJSON *root = cJSON_ParseWithLength(json, json_length);
  if (!cJSON_IsObject(root)) {
    ESP_LOGW(TAG, "Invalid configuration JSON");
    cJSON_Delete(root);
    return;
  }

  const cJSON *id = cJSON_GetObjectItem(root, "id");
  if (id &&
      (!is_uint_in_range(id, UINT8_MAX) || id->valueint != configuration.id)) {
    cJSON_Delete(root);
    return;
  }

  const cJSON *pump = cJSON_GetObjectItem(root, "pump_cycles");
  const cJSON *light = cJSON_GetObjectItem(root, "light");
  if (!pump && !light) {
    cJSON_Delete(root);
    return;
  }

  struct schedule_configuration_t candidate = get_schedule_configuration();
  const bool valid =
      (!pump || read_pump_schedule(pump, &candidate.pump_cycles)) &&
      (!light || read_light_schedule(light, &candidate.light));
  cJSON_Delete(root);
  if (!valid) {
    ESP_LOGW(TAG, "Invalid schedule configuration");
    return;
  }

  portENTER_CRITICAL(&schedule_lock);
  configuration.pump_cycles = candidate.pump_cycles;
  configuration.light = candidate.light;
  portEXIT_CRITICAL(&schedule_lock);
  save_configuration();
  handle_new_configuration_callbacks();
}

cJSON *get_config_as_json() {
  const struct schedule_configuration_t schedules =
      get_schedule_configuration();
  cJSON *root = cJSON_CreateObject();
  cJSON_AddNumberToObject(root, "id", configuration.id);

  cJSON *pump_cycles = cJSON_AddObjectToObject(root, "pump_cycles");
  cJSON_AddNumberToObject(pump_cycles, "pump_time_s",
                          schedules.pump_cycles.pump_time_s);
  cJSON_AddNumberToObject(pump_cycles, "nr_pump_cycles",
                          schedules.pump_cycles.nr_pump_cycles);

  cJSON *times_minutes_per_day_json_arr =
      cJSON_AddArrayToObject(pump_cycles, "times_minutes_per_day");
  for (size_t i = 0; i < schedules.pump_cycles.nr_pump_cycles; i++) {
    cJSON_AddItemToArray(
        times_minutes_per_day_json_arr,
        cJSON_CreateNumber(schedules.pump_cycles.times_minutes_per_day[i]));
  }

  cJSON *light = cJSON_AddObjectToObject(root, "light");
  cJSON_AddNumberToObject(light, "nr_light_changes",
                          schedules.light.nr_light_changes);
  cJSON *times_min_per_day_json_arr =
      cJSON_AddArrayToObject(light, "times_min_per_day");
  cJSON *intensity_json_arr = cJSON_AddArrayToObject(light, "intensity");
  cJSON *rise_time_min_json_arr =
      cJSON_AddArrayToObject(light, "rise_time_min");
  for (size_t i = 0; i < schedules.light.nr_light_changes; i++) {
    cJSON_AddItemToArray(
        times_min_per_day_json_arr,
        cJSON_CreateNumber(schedules.light.times_min_per_day[i]));
    cJSON_AddItemToArray(intensity_json_arr,
                         cJSON_CreateNumber(schedules.light.intensity[i]));
    cJSON_AddItemToArray(rise_time_min_json_arr,
                         cJSON_CreateNumber(schedules.light.rise_time_min[i]));
  }

  return root;
}

void handle_new_configuration_callbacks() {
  for (size_t i = 0; i < nr_task_to_notify; i++) {
    xTaskNotifyGive(tasks_to_notify[i]);
  }
}

esp_err_t add_notify_for_new_config(TaskHandle_t task) {
  if (!task) {
    return ESP_ERR_INVALID_ARG;
  }
  if (nr_task_to_notify >= CONFIG_MAX_NUMBER_TASK_TO_NOTIFY) {
    return ESP_ERR_NO_MEM;
  }

  tasks_to_notify[nr_task_to_notify] = task;
  nr_task_to_notify++;
  return ESP_OK;
}
