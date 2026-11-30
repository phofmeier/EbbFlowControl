#ifndef COMPONENTS_MQTT5_CONNECTION_INCLUDE_MQTT5_CONNECTION
#define COMPONENTS_MQTT5_CONNECTION_INCLUDE_MQTT5_CONNECTION

#include "mqtt_shared.h"

bool mqtt5_is_connected(void);

/**
 * @brief Send a message to the MQTT broker.
 *
 * @param topic topic to which the message is sent.
 * @param data data to send.
 * @return int message id of the sent message. Negative if failed.
 */
int mqtt5_sent_message(const char *topic, const char *data);

/**
 * @brief Task to check the connection and retry if it fails.
 *
 * @param pvParameters (unused)
 */
void mqtt5_check_connection_task(void *pvParameters);

/**
 * @brief Create the task that starts MQTT and retries connection failures.
 *
 * @return TaskHandle_t handle to the created task
 */
TaskHandle_t mqtt5_create_connection_checker_task(void);

#endif /* COMPONENTS_MQTT5_CONNECTION_INCLUDE_MQTT5_CONNECTION */
