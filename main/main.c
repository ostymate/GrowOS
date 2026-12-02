
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <rom/crc.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <esp_timer.h>
#include <nvs.h>
#include <nvs_flash.h>
#include <driver/gpio.h>
#include <esp_log.h>
#include <esp_system.h>
#include <math.h>

#include "webserver/webserver.h"
#include "wifi_manager/wifi_manager.h"
#include "data_structures.h"
#include "tg_bot/telegram_bot.h"
#include "config.h"
#include "commands/commands_processing.h"

#include "OTA/boot_rollback.h"

SystemConfig global_config;
SystemState global_state;
SemaphoreHandle_t global_mutex = NULL;

void config_default_init(void)
{
  // config init
  global_config.system_enabled = false;
  global_config.target_temp = DEFAULT_TARGET_TEMP;
  global_config.target_hum = DEFAULT_TARGET_HUM;
  global_config.min_temp = DEFAULT_MIN_TEMP;
  global_config.max_temp = DEFAULT_MAX_TEMP;
  global_config.min_hum = DEFAULT_MIN_HUM;
  global_config.max_hum = DEFAULT_MAX_HUM;
  // quantumboard managment
  global_config.light_on_hour = DEFAULT_LIGHT_ON_HOUR;
  global_config.light_on_minute = DEFAULT_LIGHT_ON_MINUTE;
  global_config.light_off_hour = DEFAULT_LIGHT_OFF_HOUR;
  global_config.light_off_minute = DEFAULT_LIGHT_OFF_MINUTE;
}

//  time managment
bool is_ready_for(uint64_t *timestamp_us, const uint64_t action_interval_us)
{
  uint64_t now = esp_timer_get_time();
  if (*timestamp_us == 0ULL || (now - *timestamp_us) >= action_interval_us)
  {
    *timestamp_us = now;
    return true;
  }
  return false;
}

// web server managment
void start_web_server()
{
  while (!is_ready_for_web_server())
    vTaskDelay(pdMS_TO_TICKS(100));
  web_server_init();
}

void nvs_init()
{
  if (nvs_flash_init() != ESP_OK)
  {
    nvs_flash_erase();
    nvs_flash_init();
  }
}

bool nvs_save_config()
{
  SystemConfig config;
  nvs_handle_t nvs_handle;

  if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
  {
    memcpy(&config, &global_config, sizeof(SystemConfig));
    xSemaphoreGive(global_mutex);
  }
  else
    return false;

  if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle) != ESP_OK)
    return false;

  if (nvs_set_blob(nvs_handle, NVS_KEY_CONFIG, &config, sizeof(SystemConfig)) != ESP_OK)
    goto cancel_save;

  if (nvs_set_u32(nvs_handle, NVS_KEY_CONFIG_CRC, crc32_le(0, (const uint8_t *)&config, sizeof(SystemConfig))) != ESP_OK)
    goto cancel_save;

  if (nvs_commit(nvs_handle) != ESP_OK)
    goto cancel_save;

  nvs_close(nvs_handle);
  return true;

cancel_save:
  nvs_close(nvs_handle);
  return false;
}

bool nvs_load_config()
{
  nvs_handle_t nvs_handle;
  SystemConfig loaded_config;
  uint32_t stored_checksum = 0;
  size_t required_size = sizeof(SystemConfig);

  if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle) != ESP_OK)
    return false;

  if (nvs_get_blob(nvs_handle, NVS_KEY_CONFIG, &loaded_config, &required_size) != ESP_OK)
    goto cancel_load;

  if (required_size != sizeof(SystemConfig))
    goto cancel_load;

  if (nvs_get_u32(nvs_handle, NVS_KEY_CONFIG_CRC, &stored_checksum) != ESP_OK)
    goto cancel_load;

  if (crc32_le(0, (uint8_t *)&loaded_config, sizeof(SystemConfig)) != stored_checksum)
    goto cancel_load;

  memcpy(&global_config, &loaded_config, sizeof(SystemConfig));

  nvs_close(nvs_handle);
  return true;

cancel_load:
  nvs_close(nvs_handle);
  return false;
}

void nvs_updater_task(void *parameter)
{
  while (true)
  {
    if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
    {
      if (global_state.need_to_update_nvs)
      {
        global_state.need_to_update_nvs = false;
        xSemaphoreGive(global_mutex);
        nvs_save_config();
      }
      else
        xSemaphoreGive(global_mutex);
    }
    vTaskDelay(pdMS_TO_TICKS(NVS_UPDATER_TASK_DELAY));
  }
}

void factory_button_task(void *parameter)
{
  static uint64_t factory_btn_timestamp = 0;
  static bool factory_btn = false;
  while (true)
  {
    if (gpio_get_level(FACTORY_BUTTON_PIN) == 0)
    {
      if (!factory_btn)
      {
        factory_btn_timestamp = esp_timer_get_time();
        factory_btn = true;
      }
      else if ((esp_timer_get_time() - factory_btn_timestamp) > FACTORY_RESET_HOLD_TIME_US)
      {
        if (nvs_flash_erase() == ESP_OK)
        {
          esp_restart();
        }
      }
    }
    else
      factory_btn = false;
    vTaskDelay(pdMS_TO_TICKS(FACTORY_TASK_DELAY_MS));
  }
}

void light_management()
{

  const uint16_t light_on_time = ((uint16_t)global_config.light_on_hour) * 60U + ((uint16_t)global_config.light_on_minute);
  const uint16_t light_off_time = ((uint16_t)global_config.light_off_hour) * 60U + ((uint16_t)global_config.light_off_minute);
  const uint16_t current_time = ((uint16_t)rtc_device.hour) * 60U + ((uint16_t)rtc_device.minute);

  if (global_state.safe_mode && ((esp_timer_get_time() - global_state.safe_mode_started) > SENSOR_FAIL_WARNING_INTERVAL_US))
  {
    global_state.light_mode = false;
    PIN_LOW(LIGHT_PIN);
    return;
  }

  if (!global_config.system_enabled)
  {
    global_state.light_mode = false;
    PIN_LOW(LIGHT_PIN);
    return;
  }

  if (!rtc_ok)
    return;

  if (light_on_time < light_off_time)
    global_state.light_mode = (current_time >= light_on_time && current_time < light_off_time);
  else if (light_on_time > light_off_time)
    global_state.light_mode = (current_time >= light_on_time || current_time < light_off_time);
  else
    global_state.light_mode = false;

  if (global_state.light_mode)
    PIN_HIGH(LIGHT_PIN);
  else
    PIN_LOW(LIGHT_PIN);
}

void climate_managment()
{
  static uint64_t last_climate_control_timestamp_us = 0;

  if (!is_ready_for(&last_climate_control_timestamp_us, CLIMATE_CONTROL_INTERVAL_US))
    return;

  // humidity
  global_state.humidifier = global_state.humidity < global_config.target_hum;
  global_state.humidifier &= global_state.temperature > global_config.min_temp;

  global_state.ventilation = global_state.temperature > global_config.target_temp;
  global_state.ventilation |= global_state.humidity > global_config.max_hum;

  if (global_state.safe_mode && ((esp_timer_get_time() - global_state.safe_mode_started) > SENSOR_FAIL_WARNING_INTERVAL_US))
  {
    global_state.humidifier = false;
    global_state.ventilation = false;
  }

  if (!global_config.system_enabled)
  {
    global_state.humidifier = false;
    global_state.ventilation = false;
  }

  if (global_state.humidifier)
    PIN_HIGH(HUMIDIFIER_PIN);
  else
    PIN_LOW(HUMIDIFIER_PIN);

  if (global_state.ventilation)
    PIN_HIGH(VENTILATION_PIN);
  else
    PIN_LOW(VENTILATION_PIN);
}

sht3x_t main_sensor;
sht3x_t add_sensor;
ds18b20_t soil_sensor;
ds3231_t rtc_device;
bool main_ok, add_ok, rtc_ok;
uint32_t rtc_invalid = 0;
uint32_t main_err = 0, main_suc = 0,
         add_err = 0, add_suc = 0;
uint32_t update_hour, update_minute;

void main_logic_task(void *parameter)
{

  PIN_INIT(HUMIDIFIER_PIN);
  PIN_INIT(VENTILATION_PIN);
  PIN_INIT(LIGHT_PIN);

  PIN_INIT(ADDITIONAL_SENSOR_PWR_PIN);
  PIN_INIT(MAIN_SENSOR_PWR_PIN);

  PIN_LOW(LIGHT_PIN);
  PIN_Z(ADDITIONAL_SENSOR_PWR_PIN);
  PIN_HIGH(MAIN_SENSOR_PWR_PIN);

  ds18b20_init(&soil_sensor, PIN_INIT(SOIL_SENSOR_DATA_PIN));
  sht3x_init(&main_sensor, PIN_INIT(SHT3X_SDA_PIN), PIN_INIT(SHT3X_SCL_PIN), true);
  sht3x_init(&add_sensor, PIN_INIT(SHT3X_SDA_PIN), PIN_INIT(SHT3X_SCL_PIN), true);
  ds3231_init(&rtc_device, PIN_INIT(DS3231_SDA_PIN), PIN_INIT(DS3231_SCL_PIN));

  while (true)
  {

    if (global_state.need_to_update_rtc)
    {
      rtc_device.year = 2026;
      rtc_device.month = 6;
      rtc_device.day = 18;
      rtc_device.hour = update_hour;
      rtc_device.minute = update_minute;
      rtc_device.second = 0;

      if (ds3231_set_time(&rtc_device))
        global_state.need_to_update_rtc = false;
    }
    else
      rtc_ok = ds3231_get_time(&rtc_device);

    if (rtc_ok)
      rtc_invalid = 0;
    else 
      rtc_invalid++;

    float main_temp, add_temp, main_hum, add_hum;

    PIN_HIGH(MAIN_SENSOR_PWR_PIN);
    vTaskDelay(pdMS_TO_TICKS(10));
    main_ok = sht3x_read(&main_sensor, &main_temp, &main_hum);
    PIN_Z(MAIN_SENSOR_PWR_PIN);
    vTaskDelay(pdMS_TO_TICKS(10));

    PIN_HIGH(ADDITIONAL_SENSOR_PWR_PIN);
    vTaskDelay(pdMS_TO_TICKS(10));
    add_ok = sht3x_read(&add_sensor, &add_temp, &add_hum);
    PIN_Z(ADDITIONAL_SENSOR_PWR_PIN);
    vTaskDelay(pdMS_TO_TICKS(10));

    main_suc += main_ok;
    main_err += !main_ok;
    add_suc += add_ok;
    add_err += !add_ok;

    ds18b20_update(&soil_sensor, NULL);

    if (!main_ok && !add_ok)
    {
      if (!global_state.safe_mode)
      {
        global_state.safe_mode_started = esp_timer_get_time();
        global_state.safe_mode = true;
      }
    }
    else
      global_state.safe_mode = false;

    if (main_ok && add_ok)
    {
      global_state.humidity = (main_hum + add_hum) / 2;
      global_state.temperature = (main_temp + add_temp) / 2;
    }
    else if (main_ok)
    {
      global_state.humidity = main_hum;
      global_state.temperature = main_temp;
    }
    else if (add_ok)
    {
      global_state.humidity = add_hum;
      global_state.temperature = add_temp;
    }

    light_management();
    climate_managment();

    if (global_state.safe_mode && ((esp_timer_get_time() - global_state.safe_mode_started) > SENSOR_FAIL_REBOOT_INTERVAL))
    {
      esp_restart();
    }
    vTaskDelay(pdMS_TO_TICKS(MAIN_TASK_DELAY_MS));
  }
}

const char *log_reboot_reason(void)
{
  esp_reset_reason_t reason = esp_reset_reason();
  switch (reason)
  {
  case ESP_RST_POWERON:
    return "POWERON_RESET";
  case ESP_RST_EXT:
    return "EXTERNAL_RESET";
  case ESP_RST_SW:
    return "SOFTWARE_RESET";
  case ESP_RST_PANIC:
    return "PANIC_RESET";
  case ESP_RST_INT_WDT:
    return "INTERRUPT_WDT";
  case ESP_RST_TASK_WDT:
    return "TASK_WDT";
  case ESP_RST_WDT:
    return "OTHER_WDT";
  case ESP_RST_DEEPSLEEP:
    return "DEEPSLEEP_RESET";
  case ESP_RST_BROWNOUT:
    return "BROWNOUT_RESET";
  case ESP_RST_SDIO:
    return "SDIO_RESET";
  default:
    return "UNKNOWN";
  }
}

void send_alerts(telegram_bot_t *tgbot, SystemState *state, SystemConfig *config)
{
  static bool reboot_reason_sent = false;
  static char alert[256] = {0};
  char *alert_ptr = alert;
  int written = 0;
  int remaining = sizeof(alert);

  const static uint64_t tg_notif_filter_interval = 5 * 60 * 1000 * 1000; // 30s
  static uint64_t max_temp_timestamp = 0, min_temp_timestamp = 0, max_hum_timestamp = 0, min_hum_timestamp = 0;

  memset(&alert, 0, sizeof(alert));

  if (!reboot_reason_sent)
  {
    const char *reboot_reason_str = log_reboot_reason();
    telegram_bot_broadcast(tgbot, reboot_reason_str);
    reboot_reason_sent = true;
  }

  if (state->temperature > config->max_temp)
  {
    if ((esp_timer_get_time() - max_temp_timestamp) > tg_notif_filter_interval)
    {
      written = snprintf(alert_ptr, remaining, "High temperature: %.1f \n", state->temperature);
      alert_ptr += written;
      remaining -= written;
      max_temp_timestamp = esp_timer_get_time();
    }
  }
  else
    max_temp_timestamp = esp_timer_get_time();

  if (state->temperature < config->min_temp)
  {
    if ((esp_timer_get_time() - min_temp_timestamp) > tg_notif_filter_interval)
    {
      written = snprintf(alert_ptr, remaining, "Low temperature: %.1f \n", state->temperature);
      alert_ptr += written;
      remaining -= written;
      min_temp_timestamp = esp_timer_get_time();
    }
  }
  else
    min_temp_timestamp = esp_timer_get_time();

  if (state->humidity > config->max_hum)
  {
    if ((esp_timer_get_time() - max_hum_timestamp) > tg_notif_filter_interval)
    {
      written = snprintf(alert_ptr, remaining, "High humidity: %.1f \n", state->humidity);
      alert_ptr += written;
      remaining -= written;
      max_hum_timestamp = esp_timer_get_time();
    }
  }
  else
    max_hum_timestamp = esp_timer_get_time();

  if (state->humidity < config->min_hum)
  {
    if ((esp_timer_get_time() - min_hum_timestamp) > tg_notif_filter_interval)
    {
      written = snprintf(alert_ptr, remaining, "Low humidity: %.1f \n", state->humidity);
      alert_ptr += written;
      remaining -= written;
      min_hum_timestamp = esp_timer_get_time();
    }
  }
  else
    min_hum_timestamp = esp_timer_get_time();

  if (state->safe_mode && ((esp_timer_get_time() - state->safe_mode_started) > SENSOR_FAIL_WARNING_INTERVAL_US))
  {
    written = snprintf(alert_ptr, remaining, "Both sensors failed! reboot in 60 seconds of inactivity\n");
    alert_ptr += written;
    remaining -= written;
  }

  if (rtc_invalid > 100)
  {
    written = snprintf(alert_ptr, remaining, "RTC data corrupted, set time!\n");
    alert_ptr += written;
    remaining -= written;
  }

  if (strlen(alert) > 0)
    telegram_bot_broadcast(tgbot, alert);
}

void tgbot_task(void *parameter)
{
  telegram_bot_t tgbot;
  telegram_message_t messages[1];
  uint8_t message_count;
  uint64_t last_connection_check = 0;
  const uint64_t tg_connection_check_interval_us = 5 * 1000 * 1000;

  static SystemState state = {};
  static SystemConfig config = {};

  char command[COMMAND_SIZE];
  char value[VALUE_SIZE];
  char response[RESPONSE_SIZE];

  while (true)
  {
    vTaskDelay(pdMS_TO_TICKS(TGBOT_TASK_DELAY_MS));

    while (!is_sta_connected())
      vTaskDelay(pdMS_TO_TICKS(TGBOT_TASK_DELAY_MS));

    if (is_ready_for(&last_connection_check, tg_connection_check_interval_us))
    {
      if (xSemaphoreTake(global_mutex, pdMS_TO_TICKS(MUTEX_TIMEOUT_MS)) == pdTRUE)
      {
        global_state.telegram_connected = state.telegram_connected;
        global_state.telegram_token_valid = state.telegram_token_valid;
        memcpy(&state, &global_state, sizeof(SystemState));
        memcpy(&config, &global_config, sizeof(SystemConfig));
        xSemaphoreGive(global_mutex);
      }
      else
        continue;
      if (!config.telegram_enabled)
        continue;
      if (strcmp(tgbot.token, config.token) != 0)
        telegram_bot_init(&tgbot, config.token);
      telegram_bot_set_users(&tgbot, config.users, config.user_count);
      telegram_bot_test_connection(&tgbot);
      state.telegram_connected = tgbot.connected;
      state.telegram_token_valid = tgbot.token_valid;
    }
    if (!config.telegram_enabled || !tgbot.connected || !tgbot.token_valid)
      continue;

    if (telegram_bot_get_updates(&tgbot, messages, &message_count))
    {
      for (int i = 0; i < message_count; i++)
      {
        memset(command, 0, sizeof(command));
        memset(value, 0, sizeof(value));
        memset(response, 0, sizeof(response));

        parse_simple_command(messages[i].text, command, value, sizeof(command));
        process_command(command, value, response, sizeof(response));
        telegram_bot_send_message(&tgbot, messages[i].chat_id, response);
      }
    }
    send_alerts(&tgbot, &state, &config);
  }
}

void create_tasks()
{
  xTaskCreatePinnedToCore(main_logic_task, "main_logic", MAIN_TASK_STACK, NULL, MAIN_TASK_PRIORITY, NULL, 1);
  xTaskCreatePinnedToCore(factory_button_task, "factory_button", FACTORY_TASK_STACK, NULL, FACTORY_TASK_PRIORITY, NULL, 0);
  xTaskCreatePinnedToCore(tgbot_task, "tgbot_task", TGBOT_TASK_STACK, NULL, TGBOT_TASK_PRIORITY, NULL, 0);
  xTaskCreatePinnedToCore(nvs_updater_task, "nvs_updater", NVS_UPDATER_TASK_STACK, NULL, NVS_UPDATER_TASK_PRIORITY, NULL, 0);
}

void create_mutex()
{
  global_mutex = xSemaphoreCreateMutex();

  if (global_mutex == NULL)
    esp_restart();
}

void app_main(void)
{

  nvs_init();

  boot_rollback_init();

  config_default_init();

  nvs_load_config();

  create_mutex();

  create_tasks();

  wifi_init(global_config.ssid, global_config.pass);

  start_web_server();
}
