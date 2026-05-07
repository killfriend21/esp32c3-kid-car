#include "https_server.h"
#include "ssl_cert.h"
#include "motor_control.h"
#include <LittleFS.h>
#include <Arduino.h>
#include "esp_https_server.h"
#include "esp_log.h"

static const char* TAG = "WSS";
static httpd_handle_t _srv = nullptr;
static int _fd = -1;

static void wssSendSync(httpd_req_t* req, const char* text) {
    httpd_ws_frame_t f = {};
    f.type    = HTTPD_WS_TYPE_TEXT;
    f.payload = (uint8_t*)text;
    f.len     = strlen(text);
    httpd_ws_send_frame(req, &f);
}

static void wssSendSpeed(httpd_req_t* req) {
    int left, right;
    getMotorSpeed(left, right);
    char buf[32];
    snprintf(buf, sizeof(buf), "spd:%d,%d", left, right);
    wssSendSync(req, buf);
}

static esp_err_t wsHandler(httpd_req_t* req) {
    if (req->method == HTTP_GET) {
        _fd = httpd_req_to_sockfd(req);
        ESP_LOGI(TAG, "WSS connected fd=%d", _fd);
        wssSendSpeed(req);
        return ESP_OK;
    }

    uint8_t buf[128] = {};
    httpd_ws_frame_t pkt = {};
    pkt.payload = buf;
    pkt.type    = HTTPD_WS_TYPE_TEXT;

    esp_err_t ret = httpd_ws_recv_frame(req, &pkt, sizeof(buf) - 1);
    if (ret != ESP_OK) { _fd = -1; return ret; }
    if (pkt.type == HTTPD_WS_TYPE_CLOSE) { _fd = -1; stopMotors(); return ESP_OK; }

    char* msg = (char*)buf;
    if (strcmp(msg, "stop") == 0) {
        stopMotors();
        wssSendSync(req, "spd:0,0");
    } else if (strncmp(msg, "ping:", 5) == 0) {
        char pong[32];
        snprintf(pong, sizeof(pong), "pong:%s", msg + 5);
        wssSendSync(req, pong);
    } else {
        float x, y;
        if (sscanf(msg, "%f,%f", &x, &y) == 2) {
            setMotorTarget(x, y);
            wssSendSpeed(req);
        }
    }
    return ESP_OK;
}

static esp_err_t staticHandler(httpd_req_t* req) {
    String path = req->uri;
    if (path == "/" || path.endsWith("/")) path = "/index.html";

    const char* ct = "text/plain";
    if      (path.endsWith(".html")) ct = "text/html; charset=utf-8";
    else if (path.endsWith(".js"))   ct = "application/javascript";
    else if (path.endsWith(".css"))  ct = "text/css";
    else if (path.endsWith(".ico"))  ct = "image/x-icon";

    File f = LittleFS.open(path, "r");
    if (!f) {
        f = LittleFS.open("/index.html", "r");
        ct = "text/html; charset=utf-8";
        if (!f) { httpd_resp_send_404(req); return ESP_OK; }
    }

    httpd_resp_set_type(req, ct);
    httpd_resp_set_hdr(req, "Cache-Control", "no-cache");

    uint8_t chunk[1024];
    size_t n;
    while ((n = f.read(chunk, sizeof(chunk))) > 0) {
        if (httpd_resp_send_chunk(req, (const char*)chunk, n) != ESP_OK) break;
    }
    f.close();
    httpd_resp_send_chunk(req, nullptr, 0);
    return ESP_OK;
}

void initHttpsServer() {
    httpd_ssl_config_t conf = HTTPD_SSL_CONFIG_DEFAULT();
    conf.cacert_pem  = (const uint8_t*)SSL_CERT;
    conf.cacert_len  = strlen(SSL_CERT) + 1;
    conf.prvtkey_pem = (const uint8_t*)SSL_KEY;
    conf.prvtkey_len = strlen(SSL_KEY) + 1;

    conf.httpd.max_open_sockets = 3;
    conf.httpd.stack_size       = 12288;
    conf.httpd.task_priority    = tskIDLE_PRIORITY + 5;
    conf.httpd.uri_match_fn     = httpd_uri_match_wildcard;

    if (httpd_ssl_start(&_srv, &conf) != ESP_OK) {
        ESP_LOGE(TAG, "HTTPS server start failed");
        return;
    }

    httpd_uri_t wsUri = {};
    wsUri.uri          = "/ws";
    wsUri.method       = HTTP_GET;
    wsUri.handler      = wsHandler;
    wsUri.is_websocket = true;
    httpd_register_uri_handler(_srv, &wsUri);

    httpd_uri_t fileUri = {};
    fileUri.uri     = "/*";
    fileUri.method  = HTTP_GET;
    fileUri.handler = staticHandler;
    httpd_register_uri_handler(_srv, &fileUri);

    ESP_LOGI(TAG, "HTTPS port 443 + WSS /ws ready");
}
