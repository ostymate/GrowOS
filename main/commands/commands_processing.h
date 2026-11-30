#pragma once
#include <esp_http_server.h>

// Buffer sizes
#define COMMAND_SIZE 256
#define VALUE_SIZE 128
#define RESPONSE_SIZE 1024
#define JSON_RESPONSE_SIZE (RESPONSE_SIZE + 64)
#define STATUS_JSON_SIZE 2048

esp_err_t api_control_post_handler(httpd_req_t *req);
esp_err_t api_status_get_handler(httpd_req_t *req);
bool process_command(const char *command, const char *value, char *response, size_t response_size);
bool parse_simple_command(const char *input, char *command, char *value, size_t buf_size);