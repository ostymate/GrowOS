#include <string.h>
#include <stdio.h>
#include <stdint.h>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_timer.h>

#include <esp_wifi.h>
#include <esp_netif.h>

#include "wifi_manager.h"

static const uint8_t DEFAULT_AP_MAX_CONNECTIONS = 5;
static const wifi_auth_mode_t DEFAULT_AP_AUTH = WIFI_AUTH_WPA2_PSK;
static const uint8_t WIFI_STOP_DELAY = 50;
static const uint32_t WIFI_MONITOR_INTERVAL_MS = 2000;
static const uint64_t REBOOT_WHEN_NOT_CONNECTED_INTERVAL = 5 * 60 * 1000 * 1000;

#define IP_STR_LEN 16

static wifi_config_t sta_conf = {};
static wifi_config_t ap_conf = {};
static wifi_mode_t mode = WIFI_MODE_NULL;
static wifi_ap_record_t ap_info;
static bool WIFI_INITIALIZED = false;
static char ip_str[IP_STR_LEN] = "0.0.0.0";

bool is_ready_for_web_server()
{
    return WIFI_INITIALIZED;
}

int8_t get_sta_rssi()
{
    if (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK)
    {
        return ap_info.rssi;
    }
    else
    {
        return -127;
    }
}

bool is_sta_connected()
{
    return (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK);
}

char *get_sta_ip()
{
    return (char *)ip_str;
}

const char *get_current_sta_ssid()
{
    return (const char *)sta_conf.sta.ssid;
}

const char *get_current_sta_pass()
{
    return (const char *)sta_conf.sta.password;
}

static bool is_creds_valid(const char *ssid, const char *pass)
{
    if ((ssid == NULL) || (pass == NULL))
        return false;
    return ((strlen(ssid) > 0) && (strlen(pass) >= 8) &&
            (strlen(ssid) <= 32) && (strlen(pass) <= 64));
}

static void wifi_apply_config()
{

    if (is_creds_valid((const char *)sta_conf.sta.ssid, (const char *)sta_conf.sta.password))
        mode = WIFI_MODE_STA;
    else
    {

        memset(&sta_conf, 0, sizeof(sta_conf));
        memset(&ap_conf, 0, sizeof(ap_conf));
        strlcpy((char *)ap_conf.ap.ssid, DEFAULT_AP_SSID, sizeof(ap_conf.ap.ssid));
        strlcpy((char *)ap_conf.ap.password, DEFAULT_AP_PASS, sizeof(ap_conf.ap.password));
        ap_conf.ap.authmode = DEFAULT_AP_AUTH;
        ap_conf.ap.max_connection = DEFAULT_AP_MAX_CONNECTIONS;
        mode = WIFI_MODE_AP;
    }
    esp_wifi_stop();
    vTaskDelay(pdMS_TO_TICKS(WIFI_STOP_DELAY));
    esp_wifi_set_mode(mode);

    if (mode == WIFI_MODE_STA)
    {
        esp_wifi_set_config(WIFI_IF_STA, &sta_conf);
    }

    if (mode == WIFI_MODE_AP)
    {
        esp_wifi_set_config(WIFI_IF_AP, &ap_conf);
    }

    esp_wifi_start();
}

static void wifi_monitor_task(void *pvParameters)
{
    static uint64_t connection_timestamp = 0;

    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(WIFI_MONITOR_INTERVAL_MS));

        if (mode == WIFI_MODE_STA && !is_sta_connected())
        {
            esp_wifi_connect();
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
        else
            connection_timestamp = esp_timer_get_time();

        if (esp_timer_get_time() - connection_timestamp > REBOOT_WHEN_NOT_CONNECTED_INTERVAL)
            esp_restart();

        esp_netif_ip_info_t ip_info;
        esp_netif_t *sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        if (sta_netif && esp_netif_get_ip_info(sta_netif, &ip_info) == ESP_OK)
            snprintf(ip_str, IP_STR_LEN, IPSTR, IP2STR(&ip_info.ip));
    }
}

bool setup_wifi_sta(const char *sta_ssid, const char *sta_pass)
{
    memset(&sta_conf, 0, sizeof(sta_conf));
    strlcpy((char *)sta_conf.sta.ssid, sta_ssid, sizeof(sta_conf.sta.ssid));
    strlcpy((char *)sta_conf.sta.password, sta_pass, sizeof(sta_conf.sta.password));

    wifi_apply_config();

    return true;
}

void wifi_init(const char *sta_ssid, const char *sta_pass)
{
    if (WIFI_INITIALIZED)
        return;

    esp_netif_init();
    esp_event_loop_create_default();

    esp_netif_create_default_wifi_sta();
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    cfg.nvs_enable = false;
    esp_wifi_init(&cfg);
    esp_wifi_set_storage(WIFI_STORAGE_RAM);

    memset(&sta_conf, 0, sizeof(sta_conf));

    if (is_creds_valid(sta_ssid, sta_pass))
    {
        strlcpy((char *)sta_conf.sta.ssid, sta_ssid, sizeof(sta_conf.sta.ssid));
        strlcpy((char *)sta_conf.sta.password, sta_pass, sizeof(sta_conf.sta.password));
    }

    wifi_apply_config();

    WIFI_INITIALIZED = true;

    xTaskCreatePinnedToCore(wifi_monitor_task, "wifi_monitor", 2048, NULL, 5, NULL, 0);
}