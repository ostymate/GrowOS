#pragma once

#include <stdbool.h>
#include <stdint.h>

// default AP credentials
#define DEFAULT_AP_SSID "GR0S"
#define DEFAULT_AP_PASS "qLac0-12"

void wifi_init(const char *sta_ssid, const char *sta_pass);
bool setup_wifi_sta(const char *sta_ssid, const char *sta_pass);
bool is_ready_for_web_server();
bool is_sta_connected();
char *get_sta_ip();
int8_t get_sta_rssi();
const char *get_current_sta_ssid();
const char *get_current_sta_pass();
