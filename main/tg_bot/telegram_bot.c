#include "telegram_bot.h"

static const char *TAG = "TelegramBot";

static const char *TELEGRAM_BASE_URL = "https://api.telegram.org/bot";
static const char *GET_UPDATES_FORMAT = "/getUpdates?offset=%lld&timeout=10";
static const char *SEND_MESSAGE_URL = "/sendMessage";
static const char *GET_ME_URL = "/getMe";

static char http_buffer[TELEGRAM_MAX_MESSAGE_SIZE];

static esp_err_t http_event_handler(esp_http_client_event_t *evt)
{
    switch (evt->event_id)
    {
    case HTTP_EVENT_ON_DATA:
        if (evt->user_data)
        {
            size_t *buffer_len = (size_t *)evt->user_data;
            if (*buffer_len + evt->data_len < TELEGRAM_MAX_MESSAGE_SIZE)
            {
                memcpy(http_buffer + *buffer_len, evt->data, evt->data_len);
                *buffer_len += evt->data_len;
            }
        }
        break;
    default:
        break;
    }
    return ESP_OK;
}

static bool build_telegram_url(const telegram_bot_t *bot, const char *method, char *url_buf, size_t url_len)
{
    if (!bot || !method || !url_buf)
        return false;

    int written = snprintf(url_buf, url_len, "%s%s%s", TELEGRAM_BASE_URL, bot->token, method);
    return (written > 0 && written < url_len);
}

static bool perform_https_request(telegram_bot_t *bot, const char *method,
                                  const char *post_data, char *response,
                                  size_t *response_len)
{
    if (!bot || !method)
        return false;

    char url[256];
    if (!build_telegram_url(bot, method, url, sizeof(url)))
    {
        ESP_LOGE(TAG, "Failed to build URL");
        return false;
    }

    esp_http_client_config_t config = {
        .url = url,
        .event_handler = http_event_handler,
        .user_data = response_len,
        .buffer_size = TELEGRAM_MAX_MESSAGE_SIZE,
        .buffer_size_tx = TELEGRAM_MAX_MESSAGE_SIZE,
        .timeout_ms = 5000,
        .skip_cert_common_name_check = false,
        .cert_pem = bot->root_ca,
        .keep_alive_enable = false,
        .disable_auto_redirect = true,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client)
    {
        ESP_LOGE(TAG, "Failed to initialize HTTP client");
        return false;
    }

    if (post_data)
    {
        esp_http_client_set_method(client, HTTP_METHOD_POST);
        esp_http_client_set_header(client, "Content-Type", "application/json");
        esp_http_client_set_post_field(client, post_data, strlen(post_data));
    }

    *response_len = 0;
    memset(response, 0, TELEGRAM_MAX_MESSAGE_SIZE);

    esp_err_t err = esp_http_client_perform(client);
    bool success = (err == ESP_OK);

    if (success)
    {
        int status_code = esp_http_client_get_status_code(client);
        if (status_code != 200)
        {
            ESP_LOGE(TAG, "HTTP request failed with status: %d", status_code);
            success = false;

            if (*response_len > 0)
            {
                char *desc_start = strstr(response, "\"description\":\"");
                if (desc_start)
                {
                    desc_start += 15;
                    char *desc_end = strchr(desc_start, '"');
                    if (desc_end && (desc_end - desc_start < sizeof(bot->last_error) - 1))
                    {
                        strncpy(bot->last_error, desc_start, desc_end - desc_start);
                        bot->last_error[desc_end - desc_start] = '\0';
                    }
                }
            }
        }
    }
    else
    {
        ESP_LOGE(TAG, "HTTPS request failed: %s", esp_err_to_name(err));
        snprintf(bot->last_error, sizeof(bot->last_error) - 1, "HTTP error: %s", esp_err_to_name(err));
    }

    esp_http_client_cleanup(client);
    return success;
}

void telegram_bot_init(telegram_bot_t *bot, const char *token)
{
    if (!bot || !token)
        return;

    memset(bot, 0, sizeof(telegram_bot_t));
    strlcpy(bot->token, token, TELEGRAM_MAX_TOKEN_LENGTH - 1);
    bot->last_update_id = 0;
    bot->connected = false;
    bot->token_valid = false;
    bot->root_ca = TELEGRAM_ROOT_CA;
}

void telegram_bot_set_root_ca(telegram_bot_t *bot, const char *root_ca)
{
    if (bot && root_ca)
        bot->root_ca = root_ca;
}

void telegram_bot_set_users(telegram_bot_t *bot, const uint64_t *users, uint8_t count)
{
    if (!bot || !users || count > TELEGRAM_MAX_USERS)
        return;

    memcpy(bot->users, users, count * sizeof(uint64_t));
    bot->user_count = count;
}

bool telegram_bot_test_connection(telegram_bot_t *bot)
{
    if (!bot)
        return false;

    size_t response_len = 0;
    bool success = perform_https_request(bot, GET_ME_URL, NULL, http_buffer, &response_len);

    bot->connected = success;
    bot->token_valid = false;

    if (success && response_len > 0)
    {
        if (strstr(http_buffer, "\"ok\":true") != NULL)
        {
            bot->token_valid = true;
            bot->connected = true;
            ESP_LOGI(TAG, "Telegram bot connected successfully");
            return true;
        }
        else
        {
            bot->connected = true;
            bot->token_valid = false;
            strlcpy(bot->last_error, "Invalid token", sizeof(bot->last_error) - 1);
            ESP_LOGE(TAG, "Telegram token is invalid");
            return false;
        }
    }
    else
    {
        bot->connected = false;
        bot->token_valid = false;
        if (strlen(bot->last_error) == 0)
        {
            strlcpy(bot->last_error, "Connection failed", sizeof(bot->last_error) - 1);
        }
        return false;
    }
}

bool telegram_bot_send_message(telegram_bot_t *bot, uint64_t chat_id, const char *message)
{
    if (!bot || !bot->connected || !message || !bot->token_valid)
    {
        ESP_LOGE(TAG, "Cannot send message - bot not ready");
        return false;
    }

    char post_data[512];
    int written = snprintf(post_data, sizeof(post_data),
                           "{\"chat_id\":%lld,\"text\":\"%s\"}",
                           chat_id, message);

    if (written <= 0 || written >= sizeof(post_data))
    {
        ESP_LOGE(TAG, "Message too long or formatting error");
        return false;
    }

    bool success = perform_https_request(bot, SEND_MESSAGE_URL, post_data, http_buffer, &(size_t){0});

    if (!success)
    {
        ESP_LOGE(TAG, "Failed to send message to %lld", chat_id);
    }

    return success;
}

static bool extract_int64(const char *json, const char *field, uint64_t *value)
{
    char search[32];
    snprintf(search, sizeof(search), "\"%s\":", field);
    char *start = strstr(json, search);
    if (!start)
        return false;

    start += strlen(search);
    char *end = strchr(start, ',');
    if (!end)
        end = strchr(start, '}');
    if (!end)
        return false;

    *value = atoll(start);
    return true;
}

static bool extract_string(const char *json, const char *field, char *buffer, size_t buffer_size)
{
    char search[32];
    snprintf(search, sizeof(search), "\"%s\":\"", field);
    char *start = strstr(json, search);
    if (!start)
        return false;

    start += strlen(search);
    char *end = strchr(start, '"');
    if (!end)
        return false;

    size_t len = end - start;
    if (len >= buffer_size)
        len = buffer_size - 1;

    strncpy(buffer, start, len);
    buffer[len] = '\0';
    return true;
}

bool telegram_bot_get_updates(telegram_bot_t *bot, telegram_message_t *messages, uint8_t *message_count)
{
    if (!bot || !messages || !message_count)
        return false;

    char method[128];
    snprintf(method, sizeof(method), GET_UPDATES_FORMAT, bot->last_update_id + 1);

    size_t response_len = 0;
    bool success = perform_https_request(bot, method, NULL, http_buffer, &response_len);

    if (!success || response_len == 0)
    {
        *message_count = 0;
        return false;
    }

    *message_count = 0;

    uint64_t unauthorized[TELEGRAM_MAX_USERS];
    uint8_t unauthorized_count = 0;

    char *result_start = strstr(http_buffer, "\"result\":[");
    if (!result_start)
        return false;

    char *current = result_start + 10;

    while (*current && *current != ']' && *message_count < TELEGRAM_MAX_USERS)
    {
        uint64_t update_id = 0;
        if (!extract_int64(current, "update_id", &update_id))
            break;

        if (update_id > bot->last_update_id)
        {
            bot->last_update_id = update_id;

            char *message_start = strstr(current, "\"message\":{");
            if (!message_start)
                break;

            uint64_t chat_id = 0;
            if (!extract_int64(message_start, "id", &chat_id))
                if (!extract_int64(message_start, "chat_id", &chat_id))
                    break;

            if (!telegram_bot_is_user_authorized(bot, chat_id))
            {
                bool dup = false;
                for (uint8_t i = 0; i < unauthorized_count; i++)
                {
                    if (unauthorized[i] == chat_id)
                    {
                        dup = true;
                        break;
                    }
                }
                if (!dup && unauthorized_count < TELEGRAM_MAX_USERS)
                    unauthorized[unauthorized_count++] = chat_id;

                current = strchr(current, '}');
                if (!current)
                    break;
                current++;
                continue;
            }

            char text[TELEGRAM_MAX_TEXT_LENGTH] = {0};
            if (extract_string(message_start, "text", text, sizeof(text)))
            {
                messages[*message_count].chat_id = chat_id;
                strlcpy(messages[*message_count].text, text, TELEGRAM_MAX_TEXT_LENGTH - 1);
                (*message_count)++;

                ESP_LOGI(TAG, "Received message from %lld: %s", chat_id, text);
            }

            current = strchr(message_start, '}');
            if (!current)
                break;
        }

        current = strchr(current, '{');
        if (!current)
            break;
    }

    for (uint8_t i = 0; i < unauthorized_count; i++)
    {
        char deny_msg[96];
        snprintf(deny_msg, sizeof(deny_msg), "Access denied! Your ID: %lld", unauthorized[i]);

        char post_data[256];
        int written = snprintf(post_data, sizeof(post_data),
                               "{\"chat_id\":%lld,\"text\":\"%s\"}",
                               unauthorized[i], deny_msg);
        if (written > 0 && written < sizeof(post_data))
        {
            perform_https_request(bot, SEND_MESSAGE_URL, post_data,
                                  http_buffer, &(size_t){0});
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }

    return (*message_count > 0);
}

bool telegram_bot_is_user_authorized(telegram_bot_t *bot, uint64_t chat_id)
{
    if (!bot)
        return false;

    for (int i = 0; i < bot->user_count; i++)
    {
        if (bot->users[i] == chat_id)
        {
            return true;
        }
    }
    return false;
}

void telegram_bot_broadcast(telegram_bot_t *bot, const char *message)
{
    if (!bot || !bot->connected || !message || !bot->token_valid)
        return;

    ESP_LOGI(TAG, "Broadcasting message to %d users", bot->user_count);

    for (int i = 0; i < bot->user_count; i++)
    {
        if (telegram_bot_send_message(bot, bot->users[i], message))
        {
            ESP_LOGD(TAG, "Message sent to user %d: %lld", i, bot->users[i]);
        }
        else
        {
            ESP_LOGE(TAG, "Failed to send message to user %d: %lld", i, bot->users[i]);
        }
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

bool telegram_bot_is_connected(telegram_bot_t *bot)
{
    return bot ? bot->connected : false;
}

bool telegram_bot_is_token_valid(telegram_bot_t *bot)
{
    return bot ? bot->token_valid : false;
}

const char *telegram_bot_get_last_error(telegram_bot_t *bot)
{
    return bot ? bot->last_error : "Bot not initialized";
}