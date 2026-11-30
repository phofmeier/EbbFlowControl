#ifndef CONFIG_PAGE_INCLUDE_CONFIG_PAGE
#define CONFIG_PAGE_INCLUDE_CONFIG_PAGE
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
/**
 * @brief Serve the configuration page by starting the web server
 */
esp_err_t serve_config_page(TaskHandle_t configuration_task_handle);
esp_err_t stop_config_page(void);

#endif /* CONFIG_PAGE_INCLUDE_CONFIG_PAGE */
