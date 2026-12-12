#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "dht22.h"
#include "ssd1327.h"
#include "wifi_http.h"
#include "ws2812.h"

// ============================================================================
// Wi-Fi Configuration (Loaded from .env at build time; fallback defaults below)
// ============================================================================
#ifndef WIFI_SSID
#define WIFI_SSID "YOUR_SSID"
#endif
#ifndef WIFI_PASS
#define WIFI_PASS "YOUR_PASS"
#endif
// ============================================================================
// Hardware Pin Definitions (Waveshare ESP32-C6-Zero)
// ============================================================================
#define PIN_DHT22_DATA  GPIO_NUM_4

#define PIN_OLED_CS     GPIO_NUM_0
#define PIN_OLED_SCLK   GPIO_NUM_1
#define PIN_OLED_MOSI   GPIO_NUM_2
#define PIN_OLED_DC     GPIO_NUM_3
#define PIN_OLED_RST    GPIO_NUM_5

#define PIN_WS2812_DIN  GPIO_NUM_14

#define DHT22_READ_INTERVAL_MS 2500

static const char *TAG = "weather_main";

typedef struct {
    float temperature_c;
    float humidity_pct;
    bool valid;
} weather_state_t;

static SemaphoreHandle_t s_state_mutex = NULL;
static weather_state_t s_weather_state = {
    .temperature_c = 0.0f,
    .humidity_pct = 0.0f,
    .valid = false,
};

static void get_weather_data(float *temp_c, float *hum_pct, bool *valid)
{
    if (xSemaphoreTake(s_state_mutex, portMAX_DELAY) == pdTRUE) {
        *temp_c = s_weather_state.temperature_c;
        *hum_pct = s_weather_state.humidity_pct;
        *valid = s_weather_state.valid;
        xSemaphoreGive(s_state_mutex);
    }
}

static void dht22_task(void *arg)
{
    (void)arg;
    dht22_reading_t reading = {0};

    // DHT22 requires ~1-2 s stabilization after power-up
    vTaskDelay(pdMS_TO_TICKS(1500));

    while (1) {
        esp_err_t err = dht22_read(PIN_DHT22_DATA, &reading);
        if (err == ESP_OK) {
            if (xSemaphoreTake(s_state_mutex, portMAX_DELAY) == pdTRUE) {
                s_weather_state.temperature_c = reading.temperature_c;
                s_weather_state.humidity_pct = reading.humidity_pct;
                s_weather_state.valid = true;
                xSemaphoreGive(s_state_mutex);
            }

            ESP_LOGI(TAG, "DHT22 -> Temp: %.1f C, Humidity: %.1f %%",
                     reading.temperature_c, reading.humidity_pct);

            ESP_ERROR_CHECK_WITHOUT_ABORT(ws2812_update_temperature(reading.temperature_c));
        } else {
            ESP_LOGW(TAG, "DHT22 read failed: %s", esp_err_to_name(err));
        }

        vTaskDelay(pdMS_TO_TICKS(DHT22_READ_INTERVAL_MS));
    }
}

static void oled_task(void *arg)
{
    (void)arg;
    char line_buf[32];
    char ip_buf[32];

    while (1) {
        float temp = 0.0f;
        float hum = 0.0f;
        bool valid = false;

        get_weather_data(&temp, &hum, &valid);
        wifi_http_get_ip_str(ip_buf, sizeof(ip_buf));

        ssd1327_clear(0);

        // Header
        ssd1327_draw_text(10, 6, "WEATHER STATION", 15, 1);
        ssd1327_draw_hline(4, 18, 120, 8);

        // Temperature
        ssd1327_draw_text(6, 28, "TEMP", 10, 1);
        if (valid) {
            snprintf(line_buf, sizeof(line_buf), "%.1f C", temp);
        } else {
            snprintf(line_buf, sizeof(line_buf), "--.- C");
        }
        ssd1327_draw_text(6, 40, line_buf, 15, 2);

        // Humidity
        ssd1327_draw_text(6, 66, "HUMIDITY", 10, 1);
        if (valid) {
            snprintf(line_buf, sizeof(line_buf), "%.1f %%", hum);
        } else {
            snprintf(line_buf, sizeof(line_buf), "--.- %%");
        }
        ssd1327_draw_text(6, 78, line_buf, 15, 2);

        // Wi-Fi / IP footer
        ssd1327_draw_hline(4, 104, 120, 6);
        ssd1327_draw_text(6, 112, ip_buf, 12, 1);

        ESP_ERROR_CHECK_WITHOUT_ABORT(ssd1327_flush());
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    s_state_mutex = xSemaphoreCreateMutex();
    configASSERT(s_state_mutex != NULL);

    ESP_ERROR_CHECK(dht22_init(PIN_DHT22_DATA));

    ssd1327_config_t oled_cfg = {
        .spi_host = SPI2_HOST,
        .pin_cs = PIN_OLED_CS,
        .pin_sclk = PIN_OLED_SCLK,
        .pin_mosi = PIN_OLED_MOSI,
        .pin_dc = PIN_OLED_DC,
        .pin_rst = PIN_OLED_RST,
        .clock_speed_hz = 10 * 1000 * 1000,
    };
    ESP_ERROR_CHECK(ssd1327_init(&oled_cfg));

    ESP_ERROR_CHECK(ws2812_init(PIN_WS2812_DIN));

    ESP_ERROR_CHECK(wifi_http_start(WIFI_SSID, WIFI_PASS, get_weather_data));

    xTaskCreate(dht22_task, "dht22_task", 3072, NULL, 5, NULL);
    xTaskCreate(oled_task, "oled_task", 3072, NULL, 4, NULL);

    ESP_LOGI(TAG, "Smart Weather Station initialized");
}
