#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <driver/gpio.h>

#include "config.h"
#include "sht3x.h"
#include "ds18b20.h"
#include "ds3231.h"

#pragma pack(push, 1)
typedef struct
{
    bool system_enabled;
    bool telegram_enabled;

    float target_temp;
    float target_hum;
    float min_temp;
    float max_temp;
    float min_hum;
    float max_hum;

    // quantumboard managment
    uint8_t light_on_hour;
    uint8_t light_on_minute;
    uint8_t light_off_hour;
    uint8_t light_off_minute;

    // tg settings
    char token[64];
    uint64_t users[MAX_TELEGRAM_USERS];
    uint8_t user_count;

    // wifi settings
    char ssid[32];
    char pass[64];
} SystemConfig;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct
{
    // climate states
    float temperature;
    float humidity;

    // device states
    bool humidifier;
    bool ventilation;
    bool light_mode; // light mode on/off

    // safe mode timestamp
    uint64_t safe_mode_started;
    bool safe_mode;

    // tg state
    bool telegram_connected;
    bool telegram_token_valid;

    // update state
    bool need_to_update_nvs;
    bool need_to_update_rtc;

} SystemState;
#pragma pack(pop)

extern SystemConfig global_config;
extern SystemState global_state;

extern sht3x_t main_sensor;
extern sht3x_t add_sensor;
extern ds18b20_t soil_sensor;
extern ds3231_t rtc_device;
extern uint32_t update_hour, update_minute, main_suc,
main_err, add_suc, add_err;
extern bool main_ok, add_ok, rtc_ok;

extern SemaphoreHandle_t global_mutex;
