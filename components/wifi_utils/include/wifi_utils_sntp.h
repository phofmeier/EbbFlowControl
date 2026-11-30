#ifndef COMPONENTS_WIFI_UTILS_INCLUDE_WIFI_UTILS_SNTP_H
#define COMPONENTS_WIFI_UTILS_INCLUDE_WIFI_UTILS_SNTP_H

#include "freertos/FreeRTOS.h"
#include <stdbool.h>

/**
 * @brief Start SNTP and wait up to timeout ticks before using provisional time.
 * SNTP continues in the background after this call.
 * @return True if synchronized when the clock was selected.
 */
bool wifi_utils_init_clock(TickType_t timeout);

// True once the clock has been synchronized on this boot.
bool wifi_utils_clock_is_synchronized(void);

#endif /* COMPONENTS_WIFI_UTILS_INCLUDE_WIFI_UTILS_SNTP_H */
