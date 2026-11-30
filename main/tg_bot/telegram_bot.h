#include <stdint.h>
#include <stdbool.h>
#include <esp_http_client.h>
#include <esp_log.h>
#include <string.h>
#include <stdio.h>

#define TELEGRAM_MAX_MESSAGE_SIZE 1024
#define TELEGRAM_MAX_TOKEN_LENGTH 64
#define TELEGRAM_MAX_USERS 10
#define TELEGRAM_MAX_TEXT_LENGTH 128

static const char TELEGRAM_ROOT_CA[] =
    "-----BEGIN CERTIFICATE-----\n"
    "MIIDxTCCAq2gAwIBAgIBADANBgkqhkiG9w0BAQsFADCBgzELMAkGA1UEBhMCVVMx\n"
    "EDAOBgNVBAgTB0FyaXpvbmExEzARBgNVBAcTClNjb3R0c2RhbGUxGjAYBgNVBAoT\n"
    "EUdvRGFkZHkuY29tLCBJbmMuMTEwLwYDVQQDEyhHbyBEYWRkeSBSb290IENlcnRp\n"
    "ZmljYXRlIEF1dGhvcml0eSAtIEcyMB4XDTA5MDkwMTAwMDAwMFoXDTM3MTIzMTIz\n"
    "NTk1OVowgYMxCzAJBgNVBAYTAlVTMRAwDgYDVQQIEwdBcml6b25hMRMwEQYDVQQH\n"
    "EwpTY290dHNkYWxlMRowGAYDVQQKExFHb0RhZGR5LmNvbSwgSW5jLjExMC8GA1UE\n"
    "AxMoR28gRGFkZHkgUm9vdCBDZXJ0aWZpY2F0ZSBBdXRob3JpdHkgLSBHMjCCASIw\n"
    "DQYJKoZIhvcNAQEBBQADggEPADCCAQoCggEBAL9xYgjx+lk09xvJGKP3gElY6SKD\n"
    "E6bFIEMBO4Tx5oVJnyfq9oQbTqC023CYxzIBsQU+B07u9PpPL1kwIuerGVZr4oAH\n"
    "/PMWdYA5UXvl+TW2dE6pjYIT5LY/qQOD+qK+ihVqf94Lw7YZFAXK6sOoBJQ7Rnwy\n"
    "DfMAZiLIjWltNowRGLfTshxgtDj6AozO091GB94KPutdfMh8+7ArU6SSYmlRJQVh\n"
    "GkSBjCypQ5Yj36w6gZoOKcUcqeldHraenjAKOc7xiID7S13MMuyFYkMlNAJWJwGR\n"
    "tDtwKj9useiciAF9n9T521NtYJ2/LOdYq7hfRvzOxBsDPAnrSTFcaUaz4EcCAwEA\n"
    "AaNCMEAwDwYDVR0TAQH/BAUwAwEB/zAOBgNVHQ8BAf8EBAMCAQYwHQYDVR0OBBYE\n"
    "FDqahQcQZyi27/a9BUFuIMGU2g/eMA0GCSqGSIb3DQEBCwUAA4IBAQCZ21151fmX\n"
    "WWcDYfF+OwYxdS2hII5PZYe096acvNjpL9DbWu7PdIxztDhC2gV7+AJ1uP2lsdeu\n"
    "9tfeE8tTEH6KRtGX+rcuKxGrkLAngPnon1rpN5+r5N9ss4UXnT3ZJE95kTXWXwTr\n"
    "gIOrmgIttRD02JDHBHNA7XIloKmf7J6raBKZV8aPEjoJpL1E/QYVN8Gb5DKj7Tjo\n"
    "2GTzLH4U/ALqn83/B2gX2yKQOC16jdFU8WnjXzPKej17CuPKf1855eJ1usV2GDPO\n"
    "LPAvTK33sefOT6jEm0pUBsV/fdUID+Ic/n4XuKxe9tQWskMJDE32p2u0mYRlynqI\n"
    "4uJEvlz36hz1\n"
    "-----END CERTIFICATE-----\n";

typedef struct
{
    uint64_t chat_id;
    char text[TELEGRAM_MAX_TEXT_LENGTH];
} telegram_message_t;

typedef struct
{
    char token[TELEGRAM_MAX_TOKEN_LENGTH];
    uint64_t users[TELEGRAM_MAX_USERS];
    uint8_t user_count;
    char last_error[128];
    uint64_t last_update_id;
    bool connected;
    bool token_valid;
    const char *root_ca;
} telegram_bot_t;

void telegram_bot_init(telegram_bot_t *bot, const char *token);
void telegram_bot_set_root_ca(telegram_bot_t *bot, const char *root_ca);

void telegram_bot_set_users(telegram_bot_t *bot, const uint64_t *users, uint8_t count);

bool telegram_bot_test_connection(telegram_bot_t *bot);

bool telegram_bot_send_message(telegram_bot_t *bot, uint64_t chat_id, const char *message);

bool telegram_bot_get_updates(telegram_bot_t *bot, telegram_message_t *messages, uint8_t *message_count);

bool telegram_bot_is_user_authorized(telegram_bot_t *bot, uint64_t chat_id);

void telegram_bot_broadcast(telegram_bot_t *bot, const char *message);

bool telegram_bot_is_connected(telegram_bot_t *bot);

bool telegram_bot_is_token_valid(telegram_bot_t *bot);

const char *telegram_bot_get_last_error(telegram_bot_t *bot);