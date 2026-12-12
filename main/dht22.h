#pragma once

#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float temperature_c;
    float humidity_pct;
} dht22_reading_t;

/**
 * @brief Initialize the DHT22 GPIO pin.
 *
 * @param gpio_num GPIO pin connected to DHT22 DATA line.
 * @return ESP_OK on success.
 */
esp_err_t dht22_init(gpio_num_t gpio_num);

/**
 * @brief Read temperature and humidity from DHT22 with checksum verification.
 *
 * @param gpio_num GPIO pin connected to DHT22 DATA line.
 * @param out_reading Pointer to store the parsed reading.
 * @return ESP_OK on success, ESP_ERR_TIMEOUT or ESP_ERR_INVALID_CRC on failure.
 */
esp_err_t dht22_read(gpio_num_t gpio_num, dht22_reading_t *out_reading);

#ifdef __cplusplus
}
#endif
