#pragma once

#define FIRMWARE_VERSION "1.7.5"

/* ========================== SYSTEM CONFIGURATION =========================== */

#define FACTORY_RESET_HOLD_TIME_US 5000000ULL   // 5 seconds
#define CLIMATE_CONTROL_INTERVAL_US 5000000ULL  // 5 seconds
#define SENSOR_FAIL_REBOOT_INTERVAL 60000000ULL // 60 seconds
#define SENSOR_FAIL_WARNING_INTERVAL_US 10000000ULL // 10 seconds

#define DEFAULT_LIGHT_ON_HOUR 5
#define DEFAULT_LIGHT_ON_MINUTE 30
#define DEFAULT_LIGHT_OFF_HOUR 23
#define DEFAULT_LIGHT_OFF_MINUTE 30
#define DEFAULT_TARGET_TEMP 25.0
#define DEFAULT_TARGET_HUM 50.0
#define DEFAULT_MIN_TEMP 21.0
#define DEFAULT_MAX_TEMP 27.0
#define DEFAULT_MIN_HUM 40.0
#define DEFAULT_MAX_HUM 60.0

#define MAX_TELEGRAM_USERS 10

/* ============================ RTOS CONFIGURATION ============================ */

#define MAIN_TASK_STACK 4096
#define FACTORY_TASK_STACK 4096
#define TGBOT_TASK_STACK 8192
#define NVS_UPDATER_TASK_STACK 4096

#define MAIN_TASK_PRIORITY 5
#define FACTORY_TASK_PRIORITY 2
#define TGBOT_TASK_PRIORITY 4
#define NVS_UPDATER_TASK_PRIORITY 3

#define FACTORY_TASK_DELAY_MS 1000   // 1s
#define MAIN_TASK_DELAY_MS 200       // 0.2s
#define TGBOT_TASK_DELAY_MS 1000     // 1s
#define NVS_UPDATER_TASK_DELAY 10000 // 10s
#define MUTEX_TIMEOUT_MS 300         // 0.3s

/* ============================= PIN CONFIGURATION ============================= */

#define FACTORY_BUTTON_PIN 0

#define HUMIDIFIER_PIN 4 
#define VENTILATION_PIN 19 
#define LIGHT_PIN 17  


#define MAIN_SENSOR_PWR_PIN 5
#define ADDITIONAL_SENSOR_PWR_PIN 23

#define SOIL_SENSOR_DATA_PIN 18
#define DS3231_SDA_PIN 21
#define DS3231_SCL_PIN 22
#define SHT3X_SDA_PIN 25
#define SHT3X_SCL_PIN 26


/* ================================= NVS CONFIG ================================= */

#define NVS_NAMESPACE "growos"
#define NVS_KEY_CONFIG "config"
#define NVS_KEY_CONFIG_CRC "config_crc"
