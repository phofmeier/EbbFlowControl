#include "wifi_utils_sntp.h"

#include "configuration.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"
#include "freertos/task.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>

static const char *TAG = "wifi_sntp";
static atomic_bool clock_synchronized = false;

bool wifi_utils_clock_is_synchronized(void) {
  return atomic_load(&clock_synchronized);
}

static void record_clock_sync(struct timeval *time) {
  atomic_store(&clock_synchronized, true);
}

static void set_provisional_clock(void) {
  struct tm timeinfo = {
      .tm_sec = 0,
      .tm_min = 0,
      .tm_hour = 0,
      .tm_mday = 1,
      .tm_mon = 1,
      .tm_year = 2025 - 1900,
      .tm_isdst = -1,
  };
  // initialize time as 10 min before the first pump cycle.
  // just in case the time is not set over SNTP we start pumping soon.
  const struct pump_cycle_configuration_t pump =
      get_schedule_configuration().pump_cycles;
  if (pump.nr_pump_cycles > 0) {
    const int first_pump_time_minutes_per_day =
        ((24 * 60) + (pump.times_minutes_per_day[0] - 10)) % (24 * 60);
    const int hours = first_pump_time_minutes_per_day / 60;
    const int minutes = first_pump_time_minutes_per_day % 60;
    timeinfo.tm_hour = hours;
    timeinfo.tm_min = minutes;
  }

  struct timeval initial_time = {.tv_sec = mktime(&timeinfo), .tv_usec = 0};
  settimeofday(&initial_time, NULL);
}

static esp_err_t select_clock_after_timeout(void *context) {
  // The TCP/IP thread also applies SNTP updates. Check again here so a
  // response arriving at the deadline cannot be overwritten.
  if (esp_netif_sntp_sync_wait(0) == ESP_OK) {
    return ESP_OK;
  }
  set_provisional_clock();
  return ESP_ERR_TIMEOUT;
}

bool wifi_utils_init_clock(TickType_t timeout) {
  const TickType_t started_at = xTaskGetTickCount();
  setenv("TZ", CONFIG_LOCAL_TIME_ZONE, 1);
  tzset();

  esp_sntp_config_t config =
      ESP_NETIF_SNTP_DEFAULT_CONFIG(CONFIG_WIFI_SNTP_POOL_SERVER);
  config.sync_cb = record_clock_sync;
  const esp_err_t result = esp_netif_sntp_init(&config);
  if (result != ESP_OK) {
    ESP_LOGW(TAG, "Could not start SNTP (%s). Using provisional time.",
             esp_err_to_name(result));
    set_provisional_clock();
    return false;
  }

  const TickType_t elapsed = xTaskGetTickCount() - started_at;
  const TickType_t remaining = elapsed < timeout ? timeout - elapsed : 0;
  if (esp_netif_sntp_sync_wait(remaining) == ESP_OK ||
      esp_netif_tcpip_exec(select_clock_after_timeout, NULL) == ESP_OK) {
    atomic_store(&clock_synchronized, true);
    ESP_LOGD(TAG, "System time synced.");
    return true;
  }

  ESP_LOGW(TAG, "SNTP not yet synchronized. Using provisional time.");
  return false;
}
