

#define HTTP_PORT 80

#include <esp_http_server.h>

#include "webserver.h"
#include "web_interface/main.html.gzip.h"
#include "OTA/OTA.h"
#include "commands/commands_processing.h"

static httpd_handle_t server = NULL;

// root / handler
esp_err_t root_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    httpd_resp_send(req, MAIN_HTML, MAIN_HTML_LEN);
    return ESP_OK;
}

void register_uri_handlers(httpd_handle_t server)
{
    if (!server)
        return;

    httpd_uri_t root_uri = {
        .uri = "/",
        .method = HTTP_GET,
        .handler = root_get_handler,
        .user_ctx = NULL};
    httpd_register_uri_handler(server, &root_uri);

    httpd_uri_t status_uri = {
        .uri = "/api/status",
        .method = HTTP_GET,
        .handler = api_status_get_handler,
        .user_ctx = NULL};
    httpd_register_uri_handler(server, &status_uri);

    httpd_uri_t control_uri = {
        .uri = "/api/control",
        .method = HTTP_POST,
        .handler = api_control_post_handler,
        .user_ctx = NULL};
    httpd_register_uri_handler(server, &control_uri);

    httpd_uri_t ota_uri = {
        .uri = "/doUpdate",
        .method = HTTP_POST,
        .handler = ota_update_post_handler,
        .user_ctx = NULL};
    httpd_register_uri_handler(server, &ota_uri);
}

void web_server_init()
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = HTTP_PORT;
    config.max_uri_handlers = 16;
    config.max_open_sockets = 6;
    config.stack_size = 25000;
    config.lru_purge_enable = true;
    config.recv_wait_timeout = 5;
    config.send_wait_timeout = 5;
    config.keep_alive_enable = false;
    httpd_start(&server, &config);
    register_uri_handlers(server);
}
