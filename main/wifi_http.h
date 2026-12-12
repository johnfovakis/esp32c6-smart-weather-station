#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Thread-safe callback type to retrieve the latest sensor values.
 */
typedef void (*weather_data_getter_t)(float *temp_c, float *hum_pct, bool *valid);

/**
 * @brief Start Wi-Fi in STA mode and launch the HTTP server.
 *
 * @param ssid Wi-Fi SSID.
 * @param pass Wi-Fi password.
 * @param getter Callback used by /api/data to fetch current sensor readings.
 * @return ESP_OK on success.
 */
esp_err_t wifi_http_start(const char *ssid, const char *pass, weather_data_getter_t getter);

/**
 * @brief Copy the current IPv4 address string (or "Wi-Fi connecting..." if not connected).
 *
 * @param buf Destination buffer.
 * @param buf_len Size of destination buffer.
 */
void wifi_http_get_ip_str(char *buf, size_t buf_len);

#ifdef __cplusplus
}
#endif
