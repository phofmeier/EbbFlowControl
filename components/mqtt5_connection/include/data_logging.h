#ifndef COMPONENTS_MQTT5_CONNECTION_INCLUDE_DATA_LOGGING
#define COMPONENTS_MQTT5_CONNECTION_INCLUDE_DATA_LOGGING
/**
 * @brief Data logging interface
 *
 * This interface provides functions to log data to a storage on flash.
 * If an MQTT connection is available, data is sent directly.
 * If the connection is lost, data is stored and sent when the connection is
 * reestablished.
 *
 */

#include "cJSON.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* Queue a pump transition without waiting for logging or network I/O. */
void add_pump_data_item(bool pump_on);

/**
 * @brief Add new light data to the data logging queue.
 *
 * @param intensity Intensity value to be logged.
 */
void add_light_data_item(uint16_t intensity);

/**
 * @brief Add new level data to the data logging queue.
 *
 * @param distance_mm distance in millimeters
 */
void add_level_data_item(uint16_t distance_mm);

/**
 * @brief Set a connected event.
 *
 */
void set_connected();

/**
 * @brief Set a disconnected event.
 *
 */
void set_disconnected();

/**
 * @brief Set the data published event.
 *
 * @param id message id of the published data.
 */
void set_data_published(unsigned int id);

/**
 * @brief Initialize the data logging system.
 *
 * This function initializes the data logging system, including the event queue
 * and data stores.
 */
void data_logging_init();

/**
 * @brief Create a data logging task.
 *
 * @return TaskHandle_t
 */
TaskHandle_t create_data_logging_task();

#endif /* COMPONENTS_MQTT5_CONNECTION_INCLUDE_DATA_LOGGING */
