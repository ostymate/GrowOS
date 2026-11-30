#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>
#include <inttypes.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <esp_http_server.h>
#include <esp_ota_ops.h>
#include <esp_timer.h>
#include <esp_log.h>

#include "OTA/boot_rollback.h"
#include "wifi_manager/wifi_manager.h"
#include "data_structures.h"
#include "commands_processing.h"
#include "config.h"

const char *mutex_error = "System is busy. try again!";

// Command processing with simple format: command value\n
bool process_command(const char *command, const char *value, char *response, size_t response_size)
{
  static bool reboot_requested = false;

  response[0] = '\0';
  // Validate input
  if (!command || strlen(command) >= COMMAND_SIZE)
  {
    strlcpy(response, "Command invalid", response_size);
    return false;
  }

  if (value && strlen(value) >= COMMAND_SIZE)
  {
    strlcpy(response, "Value too long", response_size);
    return false;
  }

  // System control commands
  if (strcmp(command, "enable") == 0)
  {
    if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
    {
      global_config.system_enabled = true;
      global_state.need_to_update_nvs = true;
      xSemaphoreGive(global_mutex);
      strlcpy(response, "System enabled", response_size);
      return true;
    }
    else
    {
      strlcpy(response, mutex_error, response_size);
      return false;
    }
  }
  else if (strcmp(command, "disable") == 0)
  {
    if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
    {
      global_config.system_enabled = false;
      global_state.need_to_update_nvs = true;
      xSemaphoreGive(global_mutex);
      strlcpy(response, "System disabled", response_size);
      return true;
    }
    else
    {
      strlcpy(response, mutex_error, response_size);
      return false;
    }
  }
  else if (strcmp(command, "tg_off") == 0)
  {
    if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
    {
      global_config.telegram_enabled = false;
      global_state.need_to_update_nvs = true;
      xSemaphoreGive(global_mutex);
      strlcpy(response, "Telegram disabled", response_size);
      return true;
    }
    else
    {
      strlcpy(response, "Failed to disable telegram. try again", response_size);
      return false;
    }
  }
  else if (strcmp(command, "tg_on") == 0)
  {
    if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
    {
      global_config.telegram_enabled = true;
      global_state.need_to_update_nvs = true;
      xSemaphoreGive(global_mutex);
      strlcpy(response, "Telegram enabled", response_size);
      return true;
    }
    else
    {
      strlcpy(response, "Failed to enable telegram. try again", response_size);
      return false;
    }
  }
  else if (strcmp(command, "reboot") == 0)
  {
    if (reboot_requested)
    {
      strlcpy(response, "Reboot already requested. Type 'confirm'", response_size);
      return false;
    }
    strlcpy(response, "Confirmation required! type: confirm", response_size);

    reboot_requested = true;
    return true;
  }
  else if (strcmp(command, "confirm") == 0)
  {
    if (reboot_requested)
    {
      esp_restart();
    }
  }
  else if (strcmp(command, "confirmota") == 0)
  {
    if (boot_rollback_needs_confirmation())
    {
      boot_rollback_confirm_ota();
      strlcpy(response, "OTA confirmation successful", response_size);
      return true;
    }
    else
    {
      strlcpy(response, "No OTA to confirm", response_size);
      return false;
    }
  }
  else if (strcmp(command, "cancelota") == 0)
  {
    if (boot_rollback_needs_confirmation())
    {
      boot_rollback_trigger_manual();
      strlcpy(response, "OTA canceled", response_size);
      return true;
    }
    else
    {
      strlcpy(response, "No OTA to cancel", response_size);
      return false;
    }
  }

  else if (strcmp(command, "help") == 0)
  {
    snprintf(response, response_size,
             "enable | disable - turn system on/off\n"
             "status - full system summary\n"
             "reboot - reboot device\n"
             "temp 25.5 - set temperature\n"
             "hum 55 - set humidity\n"
             "mintemp 18 - set minimum temperature\n"
             "maxtemp 28 - set maximum temperature\n"
             "minhum 40 - set minimum humidity\n"
             "maxhum 70 - set maximum humidity\n"
             "set_light_schedule <HH> <MM> <HH> <MM>\n"
             "set_rtc_time <HH> <MM>\n");
    return true;
  }
  else if (strcmp(command, "status") == 0)
  {
    snprintf(response, response_size,
             "System: %s\n"
             "Temp: %.1f C (target %.1f, min %.1f, max %.1f)\n"
             "Hum:  %.1f %% (target %.1f, min %.1f, max %.1f)\n"
             "Main sensor: %.1f C / %.1f %% %s\n"
             "Additional sensor: %.1f C / %.1f %% %s\n"
             "Soil sensor: %.1f C %s\n"
             "Humidifier: %s | Ventilation: %s | Light: %s\n"
             "Light schedule: ON %02u:%02u - OFF %02u:%02u\n"
             "RTC: %02u:%02u [%s]\n",
             global_config.system_enabled ? "ENABLED" : "DISABLED",

             global_state.temperature,
             global_config.target_temp, global_config.min_temp, global_config.max_temp,
             global_state.humidity,
             global_config.target_hum, global_config.min_hum, global_config.max_hum,

             ((float)main_sensor.temp_x10) / 10.0f,
             ((float)main_sensor.hum),
             main_ok ? "OK" : "ERR",
             ((float)add_sensor.temp_x10) / 10.0f,
             ((float)add_sensor.hum),
             add_ok ? "OK" : "ERR",
             ((float)soil_sensor.temp_x10) / 10.0f,
             soil_sensor.temp_x10 != DS18B20_TEMP_NOT_MEASURED ? "OK" : "ERR",

             global_state.humidifier ? "ON" : "OFF",
             global_state.ventilation ? "ON" : "OFF",
             global_state.light_mode ? "ON" : "OFF",

             global_config.light_on_hour, global_config.light_on_minute,
             global_config.light_off_hour, global_config.light_off_minute,
             rtc_device.hour, rtc_device.minute,
             rtc_ok ? "OK" : "INVALID");

    return true;
  }

  // Commands with values
  if (value && strlen(value) > 0)
  {

    if (strcmp(command, "set_token") == 0)
    {
      if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
      {
        global_state.need_to_update_nvs = true;
        strlcpy(global_config.token, value, sizeof(global_config.token));
        xSemaphoreGive(global_mutex);
        strlcpy(response, "TG Token SET!", response_size);
        return true;
      }
      else
      {
        strlcpy(response, "TG Token wasn't set! try again!", response_size);
        return false;
      }
    }

    else if (strcmp(command, "set_rtc_time") == 0)
    {
      uint8_t rtc_hour, rtc_minute;
      if (sscanf(value, "%" SCNu8 " %" SCNu8 "", &rtc_hour, &rtc_minute) == 2)
      {
        update_hour = rtc_hour;
        update_minute = rtc_minute;

        global_state.need_to_update_rtc = true;

        snprintf(response, response_size, "time set: %d:%d", rtc_hour, rtc_minute);
        return true;
      }
      else
      {
        snprintf(response, response_size, "invalid time!");
        return false;
      }
    }

    else if (strcmp(command, "set_light_schedule") == 0)
    {
      uint8_t light_on_hour, light_on_minute, light_off_hour, light_off_minute;
      if (sscanf(value, "%" SCNu8 " %" SCNu8 " %" SCNu8 " %" SCNu8 "", &light_on_hour, &light_on_minute, &light_off_hour, &light_off_minute) == 4)
      {
        if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
        {
          global_config.light_on_hour = light_on_hour;
          global_config.light_on_minute = light_on_minute;
          global_config.light_off_hour = light_off_hour;
          global_config.light_off_minute = light_off_minute;
          global_state.need_to_update_nvs = true;
          xSemaphoreGive(global_mutex);
          snprintf(response, response_size, "light schedule updated!");
          return true;
        }
        else
        {
          snprintf(response, response_size, "fail! schedule wasn't updated!");
          return false;
        }
      }
      else
      {
        snprintf(response, response_size, "fail! schedule wasn't updated!");
        return false;
      }
    }

    else if (strcmp(command, "temp") == 0)
    {
      float temp_value = strtof(value, NULL);
      if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
      {
        global_config.target_temp = temp_value;
        global_state.need_to_update_nvs = true;
        xSemaphoreGive(global_mutex);
        snprintf(response, response_size, "Temperature set to %.1f°C", temp_value);
        return true;
      }
      else
      {
        strlcpy(response, "Invalid temperature value", response_size);
        return false;
      }
    }

    else if (strcmp(command, "hum") == 0)
    {
      float hum_value = strtof(value, NULL);
      if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
      {
        global_config.target_hum = hum_value;
        global_state.need_to_update_nvs = true;
        xSemaphoreGive(global_mutex);
        snprintf(response, response_size, "Humidity set to %.1f%%", hum_value);
        return true;
      }
      else
      {
        strlcpy(response, "Invalid humidity value", response_size);
        return false;
      }
    }

    else if (strcmp(command, "mintemp") == 0)
    {
      float temp_value = 0.0f;
      sscanf(value, "%f", &temp_value);
      if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
      {
        global_config.min_temp = temp_value;
        global_state.need_to_update_nvs = true;
        xSemaphoreGive(global_mutex);
        snprintf(response, response_size, "Minimum temperature set to %.1f°C", temp_value);
        return true;
      }
      else
      {
        strlcpy(response, mutex_error, response_size);
        return false;
      }
    }

    else if (strcmp(command, "maxtemp") == 0)
    {
      float temp_value = strtof(value, NULL);
      if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
      {
        global_config.max_temp = temp_value;
        global_state.need_to_update_nvs = true;
        xSemaphoreGive(global_mutex);
        snprintf(response, response_size, "Maximum temperature set to %.1f°C", temp_value);
        return true;
      }
      else
      {
        strlcpy(response, "Invalid maximum temperature", response_size);
        return false;
      }
    }

    else if (strcmp(command, "minhum") == 0)
    {
      float hum_value = strtof(value, NULL);
      if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
      {
        global_config.min_hum = hum_value;
        global_state.need_to_update_nvs = true;
        xSemaphoreGive(global_mutex);
        snprintf(response, response_size, "Minimum humidity set to %.1f%%", hum_value);
        return true;
      }
      else
      {
        strlcpy(response, "Invalid minimum humidity", response_size);
        return false;
      }
    }

    else if (strcmp(command, "maxhum") == 0)
    {
      float hum_value = strtof(value, NULL);
      if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
      {
        global_config.max_hum = hum_value;
        global_state.need_to_update_nvs = true;
        xSemaphoreGive(global_mutex);
        snprintf(response, response_size, "Maximum humidity set to %.1f%%", hum_value);
        return true;
      }
      else
      {
        strlcpy(response, "Invalid maximum humidity", response_size);
        return false;
      }
    }

    else if (strcmp(command, "set_wifi") == 0)
    {
      // Format: "ssid password"
      char *space = strchr(value, ' ');
      if (space)
      {
        *space = '\0';
        const char *ssid = value;
        const char *password = space + 1;

        if (setup_wifi_sta(ssid, password))
        {
          if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
          {
            memcpy(&global_config.ssid, ssid, sizeof(global_config.ssid));
            memcpy(&global_config.pass, password, sizeof(global_config.pass));
            global_state.need_to_update_nvs = true;
            xSemaphoreGive(global_mutex);
          }
        }

        snprintf(response, response_size, "WiFi settings saved for SSID: %s", ssid);
        return true;
      }
      else
      {
        strlcpy(response, "Invalid WiFi format: ssid password", response_size);
        return false;
      }
    }

    else if (strcmp(command, "add_user") == 0)
    {
      int64_t user = atoll(value);
      if (user > 0)
      {
        if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
        {
          if (global_config.user_count < MAX_TELEGRAM_USERS)
          {
            global_config.users[global_config.user_count] = user;
            global_config.user_count += 1;
            global_state.need_to_update_nvs = true;
            snprintf(response, response_size, "User %" PRIu64 " added", user);
            xSemaphoreGive(global_mutex);
            return true;
          }
          else
          {
            snprintf(response, response_size, "User count limited: %d", MAX_TELEGRAM_USERS);
            xSemaphoreGive(global_mutex);
            return false;
          }
        }
        else
        {
          strlcpy(response, "Failed to add user ", response_size);
          return false;
        }
      }
      else
      {
        strlcpy(response, "Invalid chat ID", response_size);
        return false;
      }
    }

    else if (strcmp(command, "delete_user") == 0)
    {
      int64_t user = atoll(value);
      if (user > 0)
      {
        if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
        {
          for (int i = 0; i < global_config.user_count; i++)
          {
            if (global_config.users[i] == user)
            {
              global_config.users[i] = global_config.users[--global_config.user_count];
              global_config.users[global_config.user_count] = 0;
              global_state.need_to_update_nvs = true;
              snprintf(response, response_size, "User %" PRIu64 " deleted", user);
              xSemaphoreGive(global_mutex);
              return true;
            }
          }
          xSemaphoreGive(global_mutex);
          snprintf(response, response_size, "User %" PRIu64 " wasn't found", user);
          return false;
        }
      }
      else
      {
        strlcpy(response, "Invalid user ID", response_size);
        return false;
      }
    }
  }

  strlcpy(response, "Unknown command, type `help` for available commands", response_size);
  return false;
}

// Simple command parser: "command value\n"
bool parse_simple_command(const char *input, char *command, char *value, size_t buf_size)
{

  if (!input || strlen(input) == 0)
    return false;

  // Find newline and terminate
  char *newline = strchr(input, '\n');
  if (newline)
    *newline = '\0';

  // Find space separating command and value
  char *space = strchr(input, ' ');
  if (space)
  {
    *space = '\0';
    strlcpy(command, input, buf_size);
    strlcpy(value, space + 1, buf_size);
  }
  else
  {
    strlcpy(command, input, buf_size);
    value[0] = '\0';
  }

  return true;
}

// API control handler with simple format
esp_err_t api_control_post_handler(httpd_req_t *req)
{
  char content[COMMAND_SIZE];
  char command[COMMAND_SIZE];
  char value[COMMAND_SIZE];
  char command_response[RESPONSE_SIZE];
  char json_response[JSON_RESPONSE_SIZE];

  // Validate content length
  if (req->content_len == 0 || req->content_len >= COMMAND_SIZE)
  {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid content length");
    return ESP_FAIL;
  }

  // Receive data
  int ret = httpd_req_recv(req, content, sizeof(content) - 1);
  if (ret <= 0)
  {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Failed to receive data");
    return ESP_FAIL;
  }
  content[ret] = '\0';

  // Parse simple command format
  if (!parse_simple_command(content, command, value, sizeof(command)))
  {
    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid command format");
    return ESP_FAIL;
  }

  // Process command
  bool success = process_command(command, value, command_response, sizeof(command_response));

  // Send response
  if (success)
  {
    snprintf(json_response, sizeof(json_response), "{\"success\":true,\"message\":\"%s\"}", command_response);
  }
  else
  {
    snprintf(json_response, sizeof(json_response), "{\"success\":false,\"error\":\"%s\"}", command_response);
  }

  httpd_resp_set_type(req, "application/json");
  httpd_resp_send(req, json_response, HTTPD_RESP_USE_STRLEN);

  return ESP_OK;
}

// Status endpoint
esp_err_t api_status_get_handler(httpd_req_t *req)
{
  char json_buffer[STATUS_JSON_SIZE] = {0};
  char *json_ptr = json_buffer;
  int remaining = sizeof(json_buffer);
  int written;

  // Start JSON object
  written = snprintf(json_ptr, remaining, "{");
  if (written < 0 || written >= remaining)
    goto buffer_error;
  json_ptr += written;
  remaining -= written;

  // System states
  written = snprintf(json_ptr, remaining,
                     "\"temperature\":%.1f,"
                     "\"humidity\":%.1f,"
                     "\"humidifier\":%s,"
                     "\"ventilation\":%s,"
                     "\"light_mode\":%d,"
                     "\"telegram_connected\":%s,"
                     "\"telegram_token_valid\":%s,"
                     "\"rtc_second\":%" PRIu8 ","
                     "\"rtc_minute\":%" PRIu8 ","
                     "\"rtc_hour\":%" PRIu8 ","
                     "\"rtc_day\":%" PRIu8 ","
                     "\"rtc_month\":%" PRIu8 ","
                     "\"rtc_year\":%" PRIu16 ","
                     "\"rtc_time_valid\":%s,",
                     global_state.temperature,
                     global_state.humidity,
                     global_state.humidifier ? "true" : "false",
                     global_state.ventilation ? "true" : "false",
                     global_state.light_mode,
                     global_state.telegram_connected ? "true" : "false",
                     global_state.telegram_token_valid ? "true" : "false",
                     rtc_device.second,
                     rtc_device.minute,
                     rtc_device.hour,
                     rtc_device.day,
                     rtc_device.month,
                     rtc_device.year,
                     rtc_ok ? "true" : "false");
  if (written < 0 || written >= remaining)
    goto buffer_error;
  json_ptr += written;
  remaining -= written;

  // System config
  written = snprintf(json_ptr, remaining,
                     "\"target_temp\":%.1f,"
                     "\"target_hum\":%.1f,"
                     "\"min_temp\":%.1f,"
                     "\"max_temp\":%.1f,"
                     "\"min_hum\":%.1f,"
                     "\"max_hum\":%.1f,"
                     "\"system_enabled\":%s,"
                     "\"telegram_enabled\":%s,"
                     "\"light_on_hour\":%" PRIu16 ","
                     "\"light_on_minute\":%" PRIu16 ","
                     "\"light_off_hour\":%" PRIu16 ","
                     "\"light_off_minute\":%" PRIu16 ","
                     "\"telegram_token\":\"%s\","
                     "\"telegram_user_count\":%d,",
                     global_config.target_temp, global_config.target_hum,
                     global_config.min_temp, global_config.max_temp,
                     global_config.min_hum, global_config.max_hum,
                     global_config.system_enabled ? "true" : "false",
                     global_config.telegram_enabled ? "true" : "false",
                     global_config.light_on_hour,
                     global_config.light_on_minute,
                     global_config.light_off_hour,
                     global_config.light_off_minute,
                     global_config.token,
                     global_config.user_count);
  if (written < 0 || written >= remaining)
    goto buffer_error;
  json_ptr += written;
  remaining -= written;

  // telegram users
  if (global_config.user_count > 0)
  {
    written = snprintf(json_ptr, remaining, "\"users\":[");
    if (written < 0 || written >= remaining)
      goto buffer_error;
    json_ptr += written;
    remaining -= written;

    for (int i = 0; i < global_config.user_count; i++)
    {
      written = snprintf(json_ptr, remaining, "%" PRIu64 "%s",
                         global_config.users[i],
                         (i == (global_config.user_count - 1)) ? "]," : ",");
      if (written < 0 || written >= remaining)
        goto buffer_error;
      json_ptr += written;
      remaining -= written;
    }
  }

  // Main sensor stats
  written = snprintf(json_ptr, remaining,
                     "\"main_temp\":%.1f,"
                     "\"main_hum\":%.1f,"
                     "\"main_sht31_active\":%s,"
                     "\"main_success\":%" PRIu32 ","
                     "\"main_error\":%" PRIu32 ",",
                     ((float)main_sensor.temp_x10) / 10.0f,
                     ((float)main_sensor.hum),
                     main_ok ? "true" : "false",
                     main_suc,
                     main_err);
  if (written < 0 || written >= remaining)
    goto buffer_error;
  json_ptr += written;
  remaining -= written;

  // Additional sensor stats
  written = snprintf(json_ptr, remaining,
                     "\"add_temp\":%.1f,"
                     "\"add_hum\":%.1f,"
                     "\"add_sht31_active\":%s,"
                     "\"add_success\":%" PRIu32 ","
                     "\"add_error\":%" PRIu32 ",",
                     ((float)add_sensor.temp_x10) / 10.0f,
                     ((float)add_sensor.hum),
                     add_ok ? "true" : "false",
                     add_suc,
                     add_err);
  if (written < 0 || written >= remaining)
    goto buffer_error;
  json_ptr += written;
  remaining -= written;

  // soil sensor stats
  written = snprintf(json_ptr, remaining,
                     "\"soil_temp\":%.1f,"
                     "\"soil_active\":%s,",
                     ((float)soil_sensor.temp_x10) / 10.0f,
                     soil_sensor.temp_x10 != DS18B20_TEMP_NOT_MEASURED ? "true" : "false");
  if (written < 0 || written >= remaining)
    goto buffer_error;
  json_ptr += written;
  remaining -= written;

  // System metrics
  written = snprintf(json_ptr, remaining,
                     "\"wifi_ssid\":\"%s\","
                     "\"wifi_password\":\"%s\","
                     "\"WIFI_RSSI\":%d,"
                     "\"ip_address\":\"%s\","
                     "\"wifi_connected\":%s,"
                     "\"total_memory\":%u,"
                     "\"max_free_block\":%u,"
                     "\"free_heap\":%u,"
                     "\"version\":\"%s\","
                     "\"current_partition\":\"%s\","
                     "\"ota_needs_confirmation\":%s,"
                     "\"ota_rollback_countdown\":%d,"
                     "\"system_uptime\":%llu",
                     get_current_sta_ssid(),
                     get_current_sta_pass(),
                     get_sta_rssi(),
                     get_sta_ip(),
                     is_sta_connected() ? "true" : "false",
                     (unsigned int)heap_caps_get_total_size(MALLOC_CAP_8BIT),
                     (unsigned int)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT),
                     (unsigned int)esp_get_free_heap_size(),
                     FIRMWARE_VERSION,
                     esp_ota_get_running_partition()->label,
                     boot_rollback_needs_confirmation() ? "true" : "false",
                     (int)boot_rollback_get_countdown(),
                     esp_timer_get_time() / 1000000ULL);
  if (written < 0 || written >= remaining)
    goto buffer_error;

  json_ptr += written;
  remaining -= written;

  // Close JSON object
  written = snprintf(json_ptr, remaining, "}");
  if (written < 0 || written >= remaining)
    goto buffer_error;

  httpd_resp_set_type(req, "application/json");
  httpd_resp_send(req, json_buffer, strlen(json_buffer));
  return ESP_OK;

buffer_error:
  httpd_resp_send_500(req);
  return ESP_FAIL;
}
