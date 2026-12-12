#include "wifi_http.h"

#include <stdio.h>
#include <string.h>
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static const char *TAG = "wifi_http";

static SemaphoreHandle_t s_ip_mutex = NULL;
static char s_ip_str[32] = "Wi-Fi connecting...";
static httpd_handle_t s_server = NULL;
static weather_data_getter_t s_data_getter = NULL;

static const char INDEX_HTML[] =
    "<!DOCTYPE html>"
    "<html lang=\"en\">"
    "<head>"
    "<meta charset=\"UTF-8\">"
    "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
    "<title>ESP32-C6 Smart Weather Station</title>"
    "<style>"
    ":root{--bg:#0f172a;--card:#1e293b;--text:#f8fafc;--muted:#94a3b8;--accent:#38bdf8;}"
    "*{box-sizing:border-box;margin:0;padding:0;}"
    "body{font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;"
    "background:var(--bg);color:var(--text);min-height:100vh;display:flex;"
    "align-items:center;justify-content:center;padding:20px;}"
    ".container{width:100%;max-width:440px;background:var(--card);border-radius:20px;"
    "padding:28px;box-shadow:0 20px 40px rgba(0,0,0,0.4);border:1px solid rgba(255,255,255,0.08);}"
    "h1{font-size:1.35rem;font-weight:600;text-align:center;margin-bottom:6px;}"
    ".sub{text-align:center;font-size:0.85rem;color:var(--muted);margin-bottom:24px;}"
    ".grid{display:grid;grid-template-columns:1fr 1fr;gap:16px;}"
    ".metric{background:rgba(15,23,42,0.6);border-radius:14px;padding:20px 14px;"
    "text-align:center;border:1px solid rgba(255,255,255,0.05);}"
    ".label{font-size:0.8rem;text-transform:uppercase;letter-spacing:0.08em;color:var(--muted);margin-bottom:8px;}"
    ".value{font-size:2.1rem;font-weight:700;color:var(--accent);}"
    ".unit{font-size:1rem;font-weight:500;color:var(--muted);margin-left:2px;}"
    ".footer{margin-top:20px;text-align:center;font-size:0.78rem;color:var(--muted);}"
    ".dot{display:inline-block;width:8px;height:8px;border-radius:50%;background:#22c55e;margin-right:6px;}"
    ".dot.wait{background:#f59e0b;}"
    "</style>"
    "</head>"
    "<body>"
    "<div class=\"container\">"
    "<h1>ESP32-C6 Weather Station</h1>"
    "<div class=\"sub\">Waveshare ESP32-C6-Zero &bull; DHT22 Live</div>"
    "<div class=\"grid\">"
    "<div class=\"metric\"><div class=\"label\">Temperature</div>"
    "<div class=\"value\"><span id=\"temp\">--.-</span><span class=\"unit\">&deg;C</span></div></div>"
    "<div class=\"metric\"><div class=\"label\">Humidity</div>"
    "<div class=\"value\"><span id=\"hum\">--.-</span><span class=\"unit\">%</span></div></div>"
    "</div>"
    "<div class=\"footer\"><span id=\"dot\" class=\"dot wait\"></span>"
    "<span id=\"status\">Waiting for sensor...</span></div>"
    "</div>"
    "<script>"
    "async function refresh(){"
    "try{"
    "const r=await fetch('/api/data',{cache:'no-store'});"
    "const d=await r.json();"
    "const dot=document.getElementById('dot');"
    "const st=document.getElementById('status');"
    "if(d.valid){"
    "document.getElementById('temp').textContent=d.temperature.toFixed(1);"
    "document.getElementById('hum').textContent=d.humidity.toFixed(1);"
    "dot.className='dot';"
    "st.textContent='Live &bull; Updated '+new Date().toLocaleTimeString();"
    "}else{"
    "dot.className='dot wait';"
    "st.textContent='Sensor reading pending...';"
    "}"
    "}catch(e){"
    "document.getElementById('dot').className='dot wait';"
    "document.getElementById('status').textContent='Connection lost, retrying...';"
    "}"
    "}"
    "refresh();"
    "setInterval(refresh,3000);"
    "</script>"
    "</body>"
    "</html>";

static esp_err_t root_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, INDEX_HTML, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t api_data_get_handler(httpd_req_t *req)
{
    float temp = 0.0f;
    float hum = 0.0f;
    bool valid = false;

    if (s_data_getter != NULL) {
        s_data_getter(&temp, &hum, &valid);
    }

    char json[128];
    snprintf(json, sizeof(json),
             "{\"temperature\":%.1f,\"humidity\":%.1f,\"valid\":%s}",
             temp, hum, valid ? "true" : "false");

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_send(req, json, HTTPD_RESP_USE_STRLEN);
}

static void start_webserver(void)
{
    if (s_server != NULL) {
        return;
    }

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.lru_purge_enable = true;

    if (httpd_start(&s_server, &config) == ESP_OK) {
        httpd_uri_t root_uri = {
            .uri = "/",
            .method = HTTP_GET,
            .handler = root_get_handler,
        };
        httpd_uri_t api_uri = {
            .uri = "/api/data",
            .method = HTTP_GET,
            .handler = api_data_get_handler,
        };
        httpd_register_uri_handler(s_server, &root_uri);
        httpd_register_uri_handler(s_server, &api_uri);
        ESP_LOGI(TAG, "HTTP server started");
    } else {
        ESP_LOGE(TAG, "Failed to start HTTP server");
    }
}

static void set_ip_str(const char *str)
{
    if (xSemaphoreTake(s_ip_mutex, portMAX_DELAY) == pdTRUE) {
        snprintf(s_ip_str, sizeof(s_ip_str), "%s", str);
        xSemaphoreGive(s_ip_mutex);
    }
}

void wifi_http_get_ip_str(char *buf, size_t buf_len)
{
    if (buf == NULL || buf_len == 0) {
        return;
    }
    if (s_ip_mutex != NULL && xSemaphoreTake(s_ip_mutex, portMAX_DELAY) == pdTRUE) {
        snprintf(buf, buf_len, "%s", s_ip_str);
        xSemaphoreGive(s_ip_mutex);
    } else {
        snprintf(buf, buf_len, "Wi-Fi connecting...");
    }
}

static void wifi_event_handler(void *arg, esp_event_base_t event_base,
                               int32_t event_id, void *event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        set_ip_str("Wi-Fi connecting...");
        ESP_LOGW(TAG, "Wi-Fi disconnected, reconnecting...");
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        char ip_buf[32];
        snprintf(ip_buf, sizeof(ip_buf), IPSTR, IP2STR(&event->ip_info.ip));
        set_ip_str(ip_buf);
        ESP_LOGI(TAG, "Got IP: %s", ip_buf);
        start_webserver();
    }
}

esp_err_t wifi_http_start(const char *ssid, const char *pass, weather_data_getter_t getter)
{
    s_data_getter = getter;
    s_ip_mutex = xSemaphoreCreateMutex();
    if (s_ip_mutex == NULL) {
        return ESP_ERR_NO_MEM;
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(
        IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    wifi_config_t wifi_config = {0};
    snprintf((char *)wifi_config.sta.ssid, sizeof(wifi_config.sta.ssid), "%s", ssid);
    snprintf((char *)wifi_config.sta.password, sizeof(wifi_config.sta.password), "%s", pass);
    wifi_config.sta.threshold.authmode = (strlen(pass) > 0) ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Wi-Fi STA started (SSID: %s)", ssid);
    return ESP_OK;
}
