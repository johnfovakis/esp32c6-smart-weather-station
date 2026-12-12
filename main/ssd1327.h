#pragma once

#include <stdint.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SSD1327_WIDTH  128
#define SSD1327_HEIGHT 128

typedef struct {
    spi_host_device_t spi_host;
    gpio_num_t pin_cs;
    gpio_num_t pin_sclk;
    gpio_num_t pin_mosi;
    gpio_num_t pin_dc;
    gpio_num_t pin_rst;
    int clock_speed_hz;
} ssd1327_config_t;

esp_err_t ssd1327_init(const ssd1327_config_t *cfg);
void ssd1327_clear(uint8_t gray_level);
void ssd1327_draw_pixel(int x, int y, uint8_t gray_level);
void ssd1327_draw_hline(int x, int y, int w, uint8_t gray_level);
void ssd1327_draw_rect(int x, int y, int w, int h, uint8_t gray_level);
void ssd1327_draw_char(int x, int y, char c, uint8_t gray_level, uint8_t scale);
void ssd1327_draw_text(int x, int y, const char *text, uint8_t gray_level, uint8_t scale);
esp_err_t ssd1327_flush(void);

#ifdef __cplusplus
}
#endif
