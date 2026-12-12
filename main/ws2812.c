#include "ws2812.h"

#include <math.h>
#include <string.h>
#include "driver/rmt_tx.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "ws2812";

#define RMT_LED_STRIP_RESOLUTION_HZ 10000000 // 10 MHz -> 100 ns per tick
#define WS2812_BRIGHTNESS_MAX       51       // ~20% of 255 for safe power consumption

static rmt_channel_handle_t s_led_chan = NULL;
static rmt_encoder_handle_t s_bytes_encoder = NULL;
static uint8_t s_led_pixels[WS2812_LED_COUNT * 3]; // GRB order

static esp_err_t ws2812_flush(void)
{
    rmt_transmit_config_t tx_config = {
        .loop_count = 0,
    };
    ESP_ERROR_CHECK(rmt_transmit(s_led_chan, s_bytes_encoder, s_led_pixels, sizeof(s_led_pixels), &tx_config));
    return rmt_tx_wait_all_done(s_led_chan, pdMS_TO_TICKS(100));
}

esp_err_t ws2812_init(gpio_num_t gpio_num)
{
    rmt_tx_channel_config_t tx_chan_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .gpio_num = gpio_num,
        .mem_block_symbols = 64,
        .resolution_hz = RMT_LED_STRIP_RESOLUTION_HZ,
        .trans_queue_depth = 4,
    };
    ESP_ERROR_CHECK(rmt_new_tx_channel(&tx_chan_config, &s_led_chan));

    rmt_bytes_encoder_config_t bytes_encoder_config = {
        .bit0 = {
            .level0 = 1,
            .duration0 = 3, // 0.3 us
            .level1 = 0,
            .duration1 = 9, // 0.9 us
        },
        .bit1 = {
            .level0 = 1,
            .duration0 = 7, // 0.7 us
            .level1 = 0,
            .duration1 = 6, // 0.6 us
        },
        .flags.msb_first = 1,
    };
    ESP_ERROR_CHECK(rmt_new_bytes_encoder(&bytes_encoder_config, &s_bytes_encoder));
    ESP_ERROR_CHECK(rmt_enable(s_led_chan));

    ESP_LOGI(TAG, "WS2812 RMT driver initialized on GPIO %d (%d LEDs)", gpio_num, WS2812_LED_COUNT);
    return ws2812_clear();
}

esp_err_t ws2812_clear(void)
{
    memset(s_led_pixels, 0, sizeof(s_led_pixels));
    return ws2812_flush();
}

esp_err_t ws2812_update_temperature(float temperature_c)
{
    uint8_t r = 0, g = 0, b = 0;

    if (temperature_c < 20.0f) {
        b = WS2812_BRIGHTNESS_MAX; // Blue
    } else if (temperature_c <= 26.0f) {
        g = WS2812_BRIGHTNESS_MAX; // Green
    } else {
        r = WS2812_BRIGHTNESS_MAX; // Red
    }

    // Map 10°C..35°C proportionally to 1..8 LEDs
    float norm = (temperature_c - 10.0f) / 25.0f;
    if (norm < 0.0f) {
        norm = 0.0f;
    } else if (norm > 1.0f) {
        norm = 1.0f;
    }
    int lit_count = 1 + (int)lroundf(norm * (WS2812_LED_COUNT - 1));
    if (lit_count < 1) {
        lit_count = 1;
    } else if (lit_count > WS2812_LED_COUNT) {
        lit_count = WS2812_LED_COUNT;
    }

    memset(s_led_pixels, 0, sizeof(s_led_pixels));
    for (int i = 0; i < lit_count; i++) {
        // WS2812 expects GRB order
        s_led_pixels[i * 3 + 0] = g;
        s_led_pixels[i * 3 + 1] = r;
        s_led_pixels[i * 3 + 2] = b;
    }

    return ws2812_flush();
}
