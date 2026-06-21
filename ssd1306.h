/*
 * ssd1306.h - tiny SSD1306 128x64 driver over I2C
 */
#ifndef SSD1306_H
#define SSD1306_H

#include <stdint.h>

#define SSD1306_WIDTH   128
#define SSD1306_HEIGHT  64
#define SSD1306_PAGES   (SSD1306_HEIGHT / 8)

void ssd1306_init(void);
void ssd1306_clear(void);
void ssd1306_display(void);
void ssd1306_set_pixel(uint8_t x, uint8_t y, uint8_t on);
void ssd1306_fill_rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t on);
void ssd1306_draw_hline(uint8_t x, uint8_t y, uint8_t w);

#endif
