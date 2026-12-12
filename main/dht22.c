#include "dht22.h"

#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "dht22";
static portMUX_TYPE s_dht_mux = portMUX_INITIALIZER_UNLOCKED;

static int wait_for_level(gpio_num_t gpio_num, int expected_level, int timeout_us)
{
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(gpio_num) != expected_level) {
        if ((int)(esp_timer_get_time() - start) > timeout_us) {
            return -1;
        }
    }
    return (int)(esp_timer_get_time() - start);
}

esp_err_t dht22_init(gpio_num_t gpio_num)
{
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << gpio_num),
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&io_conf);
    if (err == ESP_OK) {
        gpio_set_level(gpio_num, 1);
    }
    return err;
}

esp_err_t dht22_read(gpio_num_t gpio_num, dht22_reading_t *out_reading)
{
    if (out_reading == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    uint8_t data[5] = {0};

    // Host start signal: pull low for at least 1 ms, then release high for 20-40 us.
    gpio_set_direction(gpio_num, GPIO_MODE_OUTPUT_OD);
    gpio_set_level(gpio_num, 0);
    esp_rom_delay_us(1200);

    portENTER_CRITICAL(&s_dht_mux);

    gpio_set_level(gpio_num, 1);
    gpio_set_direction(gpio_num, GPIO_MODE_INPUT);
    esp_rom_delay_us(30);

    // Sensor response: ~80 us low followed by ~80 us high.
    if (wait_for_level(gpio_num, 0, 100) < 0) {
        portEXIT_CRITICAL(&s_dht_mux);
        ESP_LOGW(TAG, "Timeout waiting for sensor response low");
        return ESP_ERR_TIMEOUT;
    }
    if (wait_for_level(gpio_num, 1, 100) < 0) {
        portEXIT_CRITICAL(&s_dht_mux);
        ESP_LOGW(TAG, "Timeout waiting for sensor response high");
        return ESP_ERR_TIMEOUT;
    }
    if (wait_for_level(gpio_num, 0, 100) < 0) {
        portEXIT_CRITICAL(&s_dht_mux);
        ESP_LOGW(TAG, "Timeout waiting for first data bit start");
        return ESP_ERR_TIMEOUT;
    }

    // Read 40 bits (5 bytes).
    for (int i = 0; i < 40; i++) {
        if (wait_for_level(gpio_num, 1, 80) < 0) {
            portEXIT_CRITICAL(&s_dht_mux);
            ESP_LOGW(TAG, "Timeout waiting for bit %d high", i);
            return ESP_ERR_TIMEOUT;
        }
        int high_us = wait_for_level(gpio_num, 0, 100);
        if (high_us < 0) {
            portEXIT_CRITICAL(&s_dht_mux);
            ESP_LOGW(TAG, "Timeout waiting for bit %d low", i);
            return ESP_ERR_TIMEOUT;
        }
        data[i / 8] <<= 1;
        if (high_us > 40) {
            data[i / 8] |= 1;
        }
    }

    portEXIT_CRITICAL(&s_dht_mux);

    uint8_t checksum = (uint8_t)(data[0] + data[1] + data[2] + data[3]);
    if (checksum != data[4]) {
        ESP_LOGW(TAG, "Checksum mismatch: calc=0x%02X recv=0x%02X", checksum, data[4]);
        return ESP_ERR_INVALID_CRC;
    }

    uint16_t raw_hum = ((uint16_t)data[0] << 8) | data[1];
    uint16_t raw_temp = ((uint16_t)(data[2] & 0x7F) << 8) | data[3];

    out_reading->humidity_pct = raw_hum * 0.1f;
    out_reading->temperature_c = raw_temp * 0.1f;
    if (data[2] & 0x80) {
        out_reading->temperature_c = -out_reading->temperature_c;
    }

    return ESP_OK;
}
