/**
 * @file boot_rollback.h
 * @brief Simplified OTA Rollback with Confirmation
 */

#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* Time constants */
#define MAX_QUICK_REBOOTS 3   // Maximum allowed quick reboots before rollback
#define ROLLBACK_TIMEOUT_S 60 //  timeout in seconds

/**
 * @brief Initialize boot rollback system
 */
void boot_rollback_init(void);

/**
 * @brief Notify system that OTA update completed
 */
void boot_rollback_notify_ota_complete(void);

/**
 * @brief Confirm that OTA update is working correctly
 */
void boot_rollback_confirm_ota(void);

/**
 * @brief Check if OTA needs confirmation
 * @return true if confirmation is needed
 */
bool boot_rollback_needs_confirmation(void);

/**
 * @brief Get rollback countdown in seconds
 * @return seconds until auto-rollback
 */
uint32_t boot_rollback_get_countdown(void);

/**
 * @brief Trigger manual rollback
 * @return true if rollback was successful
 */
void boot_rollback_trigger_manual(void);
