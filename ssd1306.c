/*
 * ssd1306.c - tiny SSD1306 128x64 driver over I2C
 * ------------------------------------------------------------
 * Holds a 1-bit-per-pixel framebuffer in RAM (1024 bytes for a
 * 128x64 panel) and pushes it to the display a page (8 rows) at
 * a time. Needs a 328-class AVR (or anything with >=1KB free
 * SRAM) — an ATmega8's 1KB total SRAM is too tight once you add
 * a stack and game state on top of the buffer.
 * ------------------------------------------------------------
 */

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "i2c.h"
#include "ssd1306.h"

#define SSD1306_ADDR        0x3C /* 7-bit address, most common module default */
#define SSD1306_WRITE       (SSD1306_ADDR << 1)
#define SSD1306_CMD_STREAM   0x00
#define SSD1306_DATA_STREAM  0x40

static uint8_t framebuffer[SSD1306_WIDTH * SSD1306_PAGES];

static void ssd1306_command(uint8_t cmd)
{
    i2c_start(SSD1306_WRITE);
    i2c_write(SSD1306_CMD_STREAM);
    i2c_write(cmd);
    i2c_stop();
}

void ssd1306_init(void)
{
    static const uint8_t init_sequence[] PROGMEM = {
        0xAE,       /* display off */
        0xD5, 0x80, /* clock divide */
        0xA8, 0x3F, /* multiplex ratio = 64 */
        0xD3, 0x00, /* display offset = 0 */
        0x40,       /* start line = 0 */
        0x8D, 0x14, /* enable charge pump */
        0x20, 0x00, /* horizontal addressing mode */
        0xA1,       /* segment remap (mirror X) */
        0xC8,       /* COM scan direction (mirror Y) */
        0xDA, 0x12, /* COM pins config */
        0x81, 0x7F, /* contrast */
        0xD9, 0xF1, /* pre-charge period */
        0xDB, 0x40, /* VCOMH deselect level */
        0xA4,       /* resume to RAM content display */
        0xA6,       /* normal (not inverted) display */
        0xAF        /* display on */
    };

    for (uint8_t i = 0; i < sizeof(init_sequence); i++)
        ssd1306_command(pgm_read_byte(&init_sequence[i]));

    ssd1306_clear();
    ssd1306_display();
}

void ssd1306_clear(void)
{
    memset(framebuffer, 0x00, sizeof(framebuffer));
}

void ssd1306_set_pixel(uint8_t x, uint8_t y, uint8_t on)
{
    if (x >= SSD1306_WIDTH || y >= SSD1306_HEIGHT)
        return;

    uint16_t index = x + (y / 8) * SSD1306_WIDTH;
    uint8_t bit = 1 << (y % 8);

    if (on)
        framebuffer[index] |= bit;
    else
        framebuffer[index] &= ~bit;
}

void ssd1306_fill_rect(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t on)
{
    for (uint8_t row = 0; row < h; row++)
        for (uint8_t col = 0; col < w; col++)
            ssd1306_set_pixel(x + col, y + row, on);
}

void ssd1306_draw_hline(uint8_t x, uint8_t y, uint8_t w)
{
    for (uint8_t col = 0; col < w; col++)
        ssd1306_set_pixel(x + col, y, 1);
}

void ssd1306_display(void)
{
    /* Reset the column/page window to the full screen, then stream
     * the whole framebuffer in one go (horizontal addressing mode
     * auto-advances column then page). */
    ssd1306_command(0x21);                 /* set column address   */
    ssd1306_command(0x00);
    ssd1306_command(SSD1306_WIDTH - 1);
    ssd1306_command(0x22);                 /* set page address     */
    ssd1306_command(0x00);
    ssd1306_command(SSD1306_PAGES - 1);

    for (uint16_t offset = 0; offset < sizeof(framebuffer); offset += 16) {
        i2c_start(SSD1306_WRITE);
        i2c_write(SSD1306_DATA_STREAM);
        for (uint8_t b = 0; b < 16; b++)
            i2c_write(framebuffer[offset + b]);
        i2c_stop();
    }
}
