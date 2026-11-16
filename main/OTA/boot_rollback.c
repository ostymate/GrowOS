/**
 * @file boot_rollback.c
 * @brief OTA Rollback Protection System with User Confirmation
 *
 * Features:
 * - Automatic rollback after timeout without user confirmation
 * - Protection against boot loops
 * - Manual rollback trigger
 * - Timer-based
 */
#include <stdint.h>
#include <stdbool.h>
#include <nvs_flash.h>
#include <nvs.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <esp_ota_ops.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/timers.h>

#include "boot_rollback.h"


/* NVS configuration */
static const char *NVS_NAMESPACE = "rollback";
static const char *NVS_OTA_PENDING = "ota_pending"; // Flag indicating OTA needs confirmation
static const char *NVS_BOOT_COUNT = "boot_count";   // Counter for quick reboots after OTA

#define ROLLBACK_TIMEOUT_MS (ROLLBACK_TIMEOUT_S * 1000)

static TimerHandle_t rollback_timer = NULL; // Timer for automatic rollback

/* Private function declarations */
static void save_u8(const char *key, uint8_t value);
static uint8_t read_u8(const char *key, uint8_t default_val);
static void perform_rollback(void);
static void rollback_timer_callback(TimerHandle_t xTimer);

/**
 * @brief Save uint8_t value to NVS
 */
static void save_u8(const char *key, uint8_t value)
{
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) == ESP_OK)
    {
        nvs_set_u8(handle, key, value);
        nvs_commit(handle);
        nvs_close(handle);
    }
}

/**
 * @brief Read uint8_t value from NVS
 */
static uint8_t read_u8(const char *key, uint8_t default_val)
{
    nvs_handle_t handle;
    uint8_t value = default_val;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) == ESP_OK)
    {
        nvs_get_u8(handle, key, &value);
        nvs_close(handle);
    }
    return value;
}

/**
 * @brief Timer callback for automatic rollback
 */

static void rollback_task(void *pvParameter)
{
    vTaskDelay(pdMS_TO_TICKS(100));
    perform_rollback();
}

static void rollback_timer_callback(TimerHandle_t xTimer)
{
    xTaskCreate(rollback_task, "rollback_task", 4096, NULL, 5, NULL);
}

/**
 * @brief Perform actual rollback to previous partition
 * @return true if rollback successful, false otherwise
 */
static void perform_rollback(void)
{
    const esp_partition_t *current = esp_ota_get_running_partition();

    const esp_partition_t *rollback_partition = esp_ota_get_next_update_partition(current);

    // Set boot partition to the rollback target
    esp_ota_set_boot_partition(rollback_partition);

    // Clear rollback state
    save_u8(NVS_OTA_PENDING, 0);
    save_u8(NVS_BOOT_COUNT, 0);

    esp_restart();
}

/**
 * @brief Initialize boot rollback system
 *
 * This function:
 * - Initializes NVS storage
 * - Reads persistent state
 * - Checks for quick reboot condition
 * - Starts rollback timer if OTA is pending
 */
void boot_rollback_init(void)
{
    // Read persistent state from NVS
    bool ota_pending = read_u8(NVS_OTA_PENDING, 0);
    uint8_t boot_count = read_u8(NVS_BOOT_COUNT, 0);

    if (ota_pending)
    {
        // Check for quick reboot condition (boot loop protection)
        if (boot_count >= MAX_QUICK_REBOOTS)
            perform_rollback();

        // Increment boot counter for this startup
        boot_count++;
        save_u8(NVS_BOOT_COUNT, boot_count);

        // Start rollback timer
        rollback_timer = xTimerCreate(
            "rollback_timer",
            pdMS_TO_TICKS(ROLLBACK_TIMEOUT_MS),
            pdFALSE, // One-shot timer
            NULL,
            rollback_timer_callback);
        xTimerStart(rollback_timer, 100);
    }
}

/**
 * @brief Notify system that OTA update has completed
 *
 * This should be called after successful OTA update to enable
 * rollback protection for the new firmware.
 */
void boot_rollback_notify_ota_complete(void)
{
    // Set OTA pending flag and reset boot counter

    save_u8(NVS_OTA_PENDING, 1);
    save_u8(NVS_BOOT_COUNT, 0);
}

/**
 * @brief Confirm that OTA update is working correctly
 *
 * This should be called by the user after verifying that the
 * new firmware is working properly.
 */
void boot_rollback_confirm_ota(void)
{

    save_u8(NVS_OTA_PENDING, 0);
    save_u8(NVS_BOOT_COUNT, 0);

    // Stop and delete the rollback timer if it's running
    if (rollback_timer)
    {
        xTimerStop(rollback_timer, 0);
        xTimerDelete(rollback_timer, 0);
        rollback_timer = NULL;
    }
}

/**
 * @brief Check if OTA needs confirmation
 * @return true if OTA confirmation is needed, false otherwise
 */
bool boot_rollback_needs_confirmation(void)
{
    return (rollback_timer ? 1 : 0);
}

/**
 * @brief Get remaining time until auto-rollback
 * @return seconds remaining until rollback, 0 if no rollback pending or timer expired
 */
uint32_t boot_rollback_get_countdown(void)
{
    if (!rollback_timer)
        return 0;

    // Calculate remaining time from FreeRTOS timer
    TickType_t remaining_ticks = xTimerGetExpiryTime(rollback_timer) - xTaskGetTickCount();
    uint32_t remaining_ms = remaining_ticks * portTICK_PERIOD_MS;

    // Convert to seconds
    return (remaining_ms / 1000);
}

void boot_rollback_trigger_manual(void)
{
    perform_rollback();
}