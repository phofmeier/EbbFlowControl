#include "config_page.h"

#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <stddef.h>

#include "configuration.h"

extern const char config_page_start[] asm("_binary_config_page_html_start");
extern const char config_page_end[] asm("_binary_config_page_html_end");

static const char *TAG = "config_page";
static TaskHandle_t configuration_task_handle_;
static httpd_handle_t server;

/** URL decode into dst; writes at most dst_cap bytes including trailing NUL. */
static void urldecode2(char *dst, size_t dst_cap, const char *src) {
  if (dst_cap == 0) {
    return;
  }
  size_t w = 0;
  while (*src && w + 1 < dst_cap) {
    char a, b;
    if ((*src == '%') && ((a = src[1]) && (b = src[2])) &&
        (isxdigit((unsigned char)a) && isxdigit((unsigned char)b))) {
      if (a >= 'a') {
        a = (char)(a - ('a' - 'A'));
      }
      if (a >= 'A') {
        a = (char)(a - ('A' - 10));
      } else {
        a = (char)(a - '0');
      }
      if (b >= 'a') {
        b = (char)(b - ('a' - 'A'));
      }
      if (b >= 'A') {
        b = (char)(b - ('A' - 10));
      } else {
        b = (char)(b - '0');
      }
      dst[w++] = (char)(16 * a + b);
      src += 3;
    } else if (*src == '+') {
      dst[w++] = ' ';
      src++;
    } else {
      dst[w++] = *src++;
    }
  }
  dst[w] = '\0';
}

// Helper function to replace placeholder in HTML
static void replace_placeholder(char *html, const char *placeholder,
                                const char *value) {
  char *pos = strstr(html, placeholder);
  if (pos) {
    size_t placeholder_len = strlen(placeholder);
    size_t value_len = strlen(value);
    memmove(pos + value_len, pos + placeholder_len,
            strlen(pos + placeholder_len) + 1);
    memcpy(pos, value, value_len);
  }
}

// HTTP GET Handler
static esp_err_t root_get_handler(httpd_req_t *req) {
  const char *mqtt_uri = configuration.network.mqtt_broker;
  const char *scheme_end = strstr(mqtt_uri, "://");
  if (scheme_end) {
    const char *authority = scheme_end + 3;
    if (memchr(authority, '@', strcspn(authority, "/?#"))) {
      mqtt_uri = "";
    }
  }

  // Estimated length for config values
  const u_int32_t configuration_length =
      3 +                                       // Board ID length
      strlen(configuration.network.ssid) + 40 + // Wifi status length
      strlen(mqtt_uri) + strlen(configuration.network.mqtt_username) +
      40; // MQTT status length
  // cppcheck-suppress [comparePointers, subtractPointers]
  const uint32_t root_len = config_page_end - config_page_start;
  char *html = malloc(root_len + configuration_length + 1);
  if (!html) {
    httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                        "Memory allocation failed");
    return ESP_FAIL;
  }
  memcpy(html, config_page_start, root_len);
  html[root_len] = '\0';

  // Replace placeholders with configuration values
  char board_id_str[4];
  sprintf(board_id_str, "%d", configuration.id);
  replace_placeholder(html, "{{board_id}}", board_id_str);
  replace_placeholder(html, "{{ssid}}", configuration.network.ssid);

  const char *wifi_status =
      (configuration.network.valid_bits & NETWORK_WIFI_VALID_BIT)
          ? "<span style='color: green;'>OK</span>"
          : "<span style='color: red;'>FAILED</span>";
  replace_placeholder(html, "{{wifi_status}}", wifi_status);

  replace_placeholder(html, "{{mqtt}}", mqtt_uri);
  replace_placeholder(html, "{{mqtt_username}}",
                      configuration.network.mqtt_username);
  const char *mqtt_status =
      (configuration.network.valid_bits & NETWORK_MQTT_VALID_BIT)
          ? "<span style='color: green;'>OK</span>"
          : "<span style='color: red;'>FAILED</span>";
  replace_placeholder(html, "{{mqtt_status}}", mqtt_status);

  ESP_LOGI(TAG, "Serve root");
  httpd_resp_set_type(req, "text/html");
  httpd_resp_send(req, html, strlen(html));

  free(html);
  return ESP_OK;
}

static const httpd_uri_t root = {
    .uri = "/", .method = HTTP_GET, .handler = root_get_handler};

static esp_err_t set_config_post_handler(httpd_req_t *req) {
  char buf[1024];
  const int remaining = req->content_len;

  if (remaining <= 0) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Empty body");
    return ESP_FAIL;
  }
  if (remaining > (int)sizeof(buf) - 1) {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Content too long");
    return ESP_FAIL;
  }

  int total = 0;
  while (total < remaining) {
    const int ret = httpd_req_recv(req, buf + total, remaining - total);
    if (ret < 0) {
      if (ret == HTTPD_SOCK_ERR_TIMEOUT) {
        httpd_resp_send_err(req, HTTPD_408_REQ_TIMEOUT, "Request timed out");
        return ESP_FAIL;
      }
      httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                          "Failed to receive data");
      return ESP_FAIL;
    }
    if (ret == 0) {
      httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Unexpected end of body");
      return ESP_FAIL;
    }
    total += ret;
  }
  buf[total] = '\0';

  // Parse the form data
  char *token = strtok(buf, "&");
  while (token != NULL) {
    const char *key = token;
    char *value = strchr(token, '=');
    if (value) {
      *value = '\0';
      value++;
      // URL decode value if needed, but for simplicity assume no special chars
      if (strcmp(key, "board_id") == 0) {
        configuration.id = atoi(value);
      } else if (strcmp(key, "ssid") == 0) {
        urldecode2(configuration.network.ssid,
                   sizeof(configuration.network.ssid), value);
      } else if (strcmp(key, "wifi_password") == 0) {
        urldecode2(configuration.network.password,
                   sizeof(configuration.network.password), value);
      } else if (strcmp(key, "mqtt") == 0) {
        urldecode2(configuration.network.mqtt_broker,
                   sizeof(configuration.network.mqtt_broker), value);
      } else if (strcmp(key, "mqtt_username") == 0) {
        urldecode2(configuration.network.mqtt_username,
                   sizeof(configuration.network.mqtt_username), value);
      } else if (strcmp(key, "mqtt_password") == 0) {
        urldecode2(configuration.network.mqtt_password,
                   sizeof(configuration.network.mqtt_password), value);
      }
    }
    token = strtok(NULL, "&");
  }

  // Save the configuration
  save_configuration();

  // Respond with success
  httpd_resp_set_type(req, "text/html");
  httpd_resp_send(req,
                  "<html><body>Configuration updated successfully. <a "
                  "href='/'>Back</a></body></html>",
                  -1);
  xTaskNotifyGive(configuration_task_handle_);

  return ESP_OK;
}

static const httpd_uri_t set_config = {.uri = "/setConfig",
                                       .method = HTTP_POST,
                                       .handler = set_config_post_handler};

// HTTP Error (404) Handler - Redirects all requests to the root page
esp_err_t http_404_error_handler(httpd_req_t *req, httpd_err_code_t err) {
  // Set status
  httpd_resp_set_status(req, "303 See Other");
  // Redirect to the "/" root directory
  httpd_resp_set_hdr(req, "Location", "/");
  // iOS requires content in the response to detect a captive portal, simply
  // redirecting is not sufficient.
  httpd_resp_send(req, "Redirect to the captive portal", HTTPD_RESP_USE_STRLEN);

  ESP_LOGI(TAG, "Redirecting to root");
  return ESP_OK;
}

esp_err_t serve_config_page(TaskHandle_t configuration_task_handle) {
  configuration_task_handle_ = configuration_task_handle;
  esp_log_level_set("httpd_uri", ESP_LOG_ERROR);
  esp_log_level_set("httpd_txrx", ESP_LOG_ERROR);
  esp_log_level_set("httpd_parse", ESP_LOG_ERROR);

  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  config.max_open_sockets = 5;
  config.lru_purge_enable = true;

  // Start the httpd server
  ESP_LOGI(TAG, "Starting server on port: '%d'", config.server_port);
  const esp_err_t result = httpd_start(&server, &config);
  if (result != ESP_OK) {
    return result;
  }
  ESP_ERROR_CHECK(httpd_register_uri_handler(server, &root));
  ESP_ERROR_CHECK(httpd_register_uri_handler(server, &set_config));
  ESP_ERROR_CHECK(httpd_register_err_handler(server, HTTPD_404_NOT_FOUND,
                                             http_404_error_handler));
  return ESP_OK;
}

esp_err_t stop_config_page(void) {
  const esp_err_t result = httpd_stop(server);
  if (result == ESP_OK) {
    server = NULL;
    configuration_task_handle_ = NULL;
  }
  return result;
}
