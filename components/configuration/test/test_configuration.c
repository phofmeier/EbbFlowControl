#include "configuration.h"
#include "nvs_flash.h"
#include "unity.h"

TEST_CASE("configuration ignores updates for a different controller",
          "[configuration]") {
  TEST_ESP_OK(nvs_flash_init());

  const struct configuration_t original = configuration;
  configuration.id = 45;
  configuration.pump_cycles.pump_time_s = 120;
  const char json[] = "{\"id\":46,\"pump_cycles\":{\"pump_time_s\":37}}";
  set_config_from_json(json, sizeof(json) - 1);
  const unsigned short pump_time_s = configuration.pump_cycles.pump_time_s;
  configuration = original;

  TEST_ASSERT_EQUAL_UINT16(120, pump_time_s);
}

TEST_CASE("configuration reloads a partial update from flash",
          "[configuration]") {
  TEST_ESP_OK(nvs_flash_init());

  const struct configuration_t original = configuration;
  const struct configuration_t test_configuration = {
      .id = 45,
      .pump_cycles = {.pump_time_s = 120,
                      .nr_pump_cycles = 2,
                      .times_minutes_per_day = {360, 720}},
      .network = {.ssid = "test-network", .valid_bits = NETWORK_WIFI_VALID_BIT},
      .light = {.nr_light_changes = 1,
                .times_min_per_day = {360},
                .intensity = {800},
                .rise_time_min = {20}},
  };
  configuration = test_configuration;
  const char json[] = "{\"pump_cycles\":{\"pump_time_s\":37}}";
  set_config_from_json(json, sizeof(json) - 1);

  configuration = (struct configuration_t){0};
  const esp_err_t deinit_result = nvs_flash_deinit();
  const esp_err_t init_result = nvs_flash_init();
  if (init_result == ESP_OK) {
    load_configuration();
  }
  const struct configuration_t loaded = configuration;
  configuration = original;

  TEST_ESP_OK(deinit_result);
  TEST_ESP_OK(init_result);
  TEST_ASSERT_EQUAL_UINT8(45, loaded.id);
  TEST_ASSERT_EQUAL_UINT16(37, loaded.pump_cycles.pump_time_s);
  TEST_ASSERT_EQUAL_UINT16(2, loaded.pump_cycles.nr_pump_cycles);
  TEST_ASSERT_EQUAL_UINT16_ARRAY(
      test_configuration.pump_cycles.times_minutes_per_day,
      loaded.pump_cycles.times_minutes_per_day, 2);
  TEST_ASSERT_EQUAL_STRING("test-network", loaded.network.ssid);
  TEST_ASSERT_EQUAL_UINT8(NETWORK_WIFI_VALID_BIT, loaded.network.valid_bits);
  TEST_ASSERT_EQUAL_UINT8(1, loaded.light.nr_light_changes);
  TEST_ASSERT_EQUAL_UINT16(360, loaded.light.times_min_per_day[0]);
  TEST_ASSERT_EQUAL_UINT16(800, loaded.light.intensity[0]);
  TEST_ASSERT_EQUAL_UINT8(20, loaded.light.rise_time_min[0]);
}

TEST_CASE("configuration rejects an invalid schedule without partial updates",
          "[configuration]") {
  TEST_ESP_OK(nvs_flash_init());

  const struct configuration_t original = configuration;
  configuration.pump_cycles.pump_time_s = 120;
  configuration.light.nr_light_changes = 1;
  configuration.light.intensity[0] = 800;

  const char json[] =
      "{\"pump_cycles\":{\"pump_time_s\":37},"
      "\"light\":{\"nr_light_changes\":2,\"times_min_per_day\":[720,360],"
      "\"intensity\":[0,1000],\"rise_time_min\":[0,0]}}";
  set_config_from_json(json, sizeof(json) - 1);
  cJSON *current = get_config_as_json();
  configuration = original;
  save_configuration();

  const cJSON *pump = cJSON_GetObjectItem(current, "pump_cycles");
  const cJSON *light = cJSON_GetObjectItem(current, "light");
  const int duration = cJSON_GetObjectItem(pump, "pump_time_s")->valueint;
  const int count = cJSON_GetObjectItem(light, "nr_light_changes")->valueint;
  const cJSON *intensity = cJSON_GetObjectItem(light, "intensity");
  const int first_intensity = cJSON_GetArrayItem(intensity, 0)->valueint;
  cJSON_Delete(current);

  TEST_ASSERT_EQUAL_INT(120, duration);
  TEST_ASSERT_EQUAL_INT(1, count);
  TEST_ASSERT_EQUAL_INT(800, first_intensity);
}
