#pragma once

#include <stdint.h>
#include "driver/gpio.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define WS2812_LED_COUNT 8

/**
 * @brief Initialize the WS2812 LED bar using the RMT TX driver.
 *
 * @param gpio_num GPIO connected to DIN of the WS2812 bar.
 * @return ESP_OK on success.
 */
esp_err_t ws2812_init(gpio_num_t gpio_num);

/**
 * @brief Update the 8-LED bar based on temperature (°C) at ~20% brightness.
 *        <20°C: Blue, 20-26°C: Green, >26°C: Red.
 *        Number of lit LEDs scales proportionally with temperature.
 *
 * @param temperature_c Current temperature in degrees Celsius.
 * @return ESP_OK on success.
 */
esp_err_t ws2812_update_temperature(float temperature_c);

/**
 * @brief Turn off all LEDs on the bar.
 *
 * @return ESP_OK on success.
 */
esp_err_t ws2812_clear(void);

#ifdef __cplusplus
}
#endif
