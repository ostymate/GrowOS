#include <esp_http_server.h>
#include <esp_ota_ops.h>

#include "boot_rollback.h"
#include "OTA.h"

#define OTA_MAX_SIZE 2 * 1024 * 1024 // 2mb
#define OTA_BUFF 1024                // 1kb
#define DELAY_BEFORE_RESTART_MS 2000 // 2s

// OTA API
esp_err_t ota_update_post_handler(httpd_req_t *req)
{
    if (req->content_len == 0 || req->content_len >= OTA_MAX_SIZE)
    {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid binary size");
        return ESP_FAIL;
    }

    const esp_partition_t *update_partition = esp_ota_get_next_update_partition(NULL);
    if (!update_partition)
    {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "No OTA partition found");
        return ESP_FAIL;
    }

    esp_ota_handle_t ota_handle;

    if (esp_ota_begin(update_partition, OTA_SIZE_UNKNOWN, &ota_handle) != ESP_OK)
    {

        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA begin failed");
        return ESP_FAIL;
    }

    char buf[OTA_BUFF];
    int received;
    size_t total_received = 0;

    while ((received = httpd_req_recv(req, buf, sizeof(buf))) > 0)
    {
        if (esp_ota_write(ota_handle, buf, received) != ESP_OK)
        {

            esp_ota_abort(ota_handle);
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA write failed");
            return ESP_FAIL;
        }
        total_received += received;
    }

    if (received < 0 && received != HTTPD_SOCK_ERR_TIMEOUT)
    {

        esp_ota_abort(ota_handle);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA receive failed");
        return ESP_FAIL;
    }

    if (esp_ota_end(ota_handle) != ESP_OK)
    {

        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA end failed");
        return ESP_FAIL;
    }

    if (esp_ota_set_boot_partition(update_partition) != ESP_OK)
    {

        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Set boot failed");
        return ESP_FAIL;
    }

    boot_rollback_notify_ota_complete();

    httpd_resp_send(req, "OTA OK", HTTPD_RESP_USE_STRLEN);

    vTaskDelay(pdMS_TO_TICKS(DELAY_BEFORE_RESTART_MS));
    esp_restart();

    return ESP_OK;
}
