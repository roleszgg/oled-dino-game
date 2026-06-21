/*
 * dino_game.c - Chrome-"Dino"-style runner on a 128x64 SSD1306 OLED
 * ------------------------------------------------------------
 * Target: ATmega328P @ 16 MHz (Arduino Uno-class board), but it
 * will run on any AVR with >=1.5KB free SRAM and a hardware TWI.
 *
 * Wiring:
 *   OLED SDA -> A4 (PC4)   OLED SCL -> A5 (PC5)   (hardware TWI pins)
 *   OLED VCC -> 3V3/5V (check your module)         OLED GND -> GND
 *   Jump button -> PD2, other leg to GND (internal pull-up enabled,
 *                  so the pin reads LOW while pressed)
 *
 * Gameplay: the dino sits on the ground line; press the button to
 * jump over the incoming cactus blocks. Score increments every time
 * an obstacle is dodged. On collision the screen flashes "GAME OVER"
 * and the game auto-restarts after a short pause.
 *
 * Build (example, from this folder):
 *   avr-gcc -mmcu=atmega328p -DF_CPU=16000000UL -Os -Wall \
 *       -o dino_game.elf i2c.c ssd1306.c dino_game.c
 *   avr-objcopy -O ihex dino_game.elf dino_game.hex
 * ------------------------------------------------------------
 */

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#include <avr/io.h>
#include <util/delay.h>
#include <stdint.h>
#include "i2c.h"
#include "ssd1306.h"

/* ---------------- tiny 3x5 bitmap font (digits + GAME OVER letters) ---------------- */
/* Each glyph is 5 rows; only the low 3 bits of each row are used (bit2=left col). */
static uint8_t font_glyph(char c, uint8_t row)
{
    static const uint8_t DIGITS[10][5] = {
        {0b111,0b101,0b101,0b101,0b111}, /* 0 */
        {0b010,0b110,0b010,0b010,0b111}, /* 1 */
        {0b111,0b001,0b111,0b100,0b111}, /* 2 */
        {0b111,0b001,0b111,0b001,0b111}, /* 3 */
        {0b101,0b101,0b111,0b001,0b001}, /* 4 */
        {0b111,0b100,0b111,0b001,0b111}, /* 5 */
        {0b111,0b100,0b111,0b101,0b111}, /* 6 */
        {0b111,0b001,0b001,0b001,0b001}, /* 7 */
        {0b111,0b101,0b111,0b101,0b111}, /* 8 */
        {0b111,0b101,0b111,0b001,0b111}, /* 9 */
    };

    if (c >= '0' && c <= '9')
        return DIGITS[c - '0'][row];

    switch (c) {
        case 'G': { static const uint8_t g[5] = {0b111,0b100,0b101,0b101,0b111}; return g[row]; }
        case 'A': { static const uint8_t a[5] = {0b010,0b101,0b111,0b101,0b101}; return a[row]; }
        case 'M': { static const uint8_t m[5] = {0b101,0b111,0b111,0b101,0b101}; return m[row]; }
        case 'E': { static const uint8_t e[5] = {0b111,0b100,0b111,0b100,0b111}; return e[row]; }
        case 'O': { static const uint8_t o[5] = {0b111,0b101,0b101,0b101,0b111}; return o[row]; }
        case 'V': { static const uint8_t v[5] = {0b101,0b101,0b101,0b101,0b010}; return v[row]; }
        case 'R': { static const uint8_t r[5] = {0b111,0b101,0b111,0b110,0b101}; return r[row]; }
        default:  return 0; /* space / unsupported -> blank */
    }
}

static uint8_t draw_char(uint8_t x, uint8_t y, char c, uint8_t scale)
{
    for (uint8_t row = 0; row < 5; row++) {
        uint8_t bits = font_glyph(c, row);
        for (uint8_t col = 0; col < 3; col++) {
            if (bits & (1 << (2 - col)))
                ssd1306_fill_rect(x + col * scale, y + row * scale, scale, scale, 1);
        }
    }
    return (3 * scale) + scale; /* glyph width + 1 column of spacing */
}

static void draw_string(uint8_t x, uint8_t y, const char *str, uint8_t scale)
{
    while (*str) {
        x += draw_char(x, y, *str, scale);
        str++;
    }
}

static void draw_number(uint8_t x, uint8_t y, uint16_t value, uint8_t scale)
{
    char digits[6];
    uint8_t n = 0;

    if (value == 0) {
        digits[n++] = '0';
    } else {
        while (value > 0 && n < sizeof(digits)) {
            digits[n++] = (char)('0' + (value % 10));
            value /= 10;
        }
    }

    /* digits[] is least-significant-first; draw it reversed */
    while (n > 0) {
        n--;
        x += draw_char(x, y, digits[n], scale);
    }
}

/* ---------------- game constants ---------------- */
#define GROUND_Y      54
#define DINO_X        8
#define DINO_W        8
#define DINO_H        10
#define OBSTACLE_W    6
#define GRAVITY       1
#define JUMP_VELOCITY (-9)
#define FRAME_DELAY_MS 35

#define BUTTON_DDR  DDRD
#define BUTTON_PORT PORTD
#define BUTTON_PIN  PIND
#define BUTTON_BIT  PD2

/* tiny LCG so obstacle height/gaps vary without extra hardware */
static uint16_t rng_state = 12345;
static uint8_t next_random(uint8_t max)
{
    rng_state = rng_state * 25173 + 13849;
    return (uint8_t)((rng_state >> 8) % max);
}

static void button_init(void)
{
    BUTTON_DDR &= (uint8_t)~(1 << BUTTON_BIT);
    BUTTON_PORT |= (1 << BUTTON_BIT); /* enable pull-up: idle = HIGH */
}

static uint8_t button_pressed(void)
{
    return !(BUTTON_PIN & (1 << BUTTON_BIT));
}

static void show_game_over(uint16_t score)
{
    for (uint8_t flash = 0; flash < 3; flash++) {
        ssd1306_clear();
        draw_string(22, 20, "GAME", 2);
        draw_string(16, 38, "OVER", 2);
        ssd1306_display();
        _delay_ms(250);
        ssd1306_clear();
        ssd1306_display();
        _delay_ms(150);
    }

    ssd1306_clear();
    draw_string(22, 16, "GAME", 2);
    draw_string(16, 34, "OVER", 2);
    draw_number(40, 52, score, 1);
    ssd1306_display();
    _delay_ms(1200);
}

int main(void)
{
    button_init();
    i2c_init();
    ssd1306_init();

    while (1) {
        /* ----- reset state for a fresh run ----- */
        int8_t dino_y_offset = 0;   /* 0 = standing on the ground */
        int8_t dino_velocity = 0;
        uint8_t is_jumping = 0;

        uint8_t obstacle_x = SSD1306_WIDTH - 1;
        uint8_t obstacle_h = 12 + next_random(10);
        uint16_t score = 0;
        uint8_t obstacle_speed = 2;

        while (1) {
            /* ----- input ----- */
            if (button_pressed() && !is_jumping) {
                is_jumping = 1;
                dino_velocity = JUMP_VELOCITY;
            }

            /* ----- physics ----- */
            if (is_jumping) {
                dino_velocity += GRAVITY;
                dino_y_offset += dino_velocity;
                if (dino_y_offset >= 0) {
                    dino_y_offset = 0;
                    dino_velocity = 0;
                    is_jumping = 0;
                }
            }

            /* ----- obstacle movement ----- */
            if (obstacle_x < obstacle_speed) {
                obstacle_x = SSD1306_WIDTH - 1;
                obstacle_h = 12 + next_random(10);
                score++;
                if (score % 5 == 0 && obstacle_speed < 6)
                    obstacle_speed++; /* gentle difficulty ramp */
            } else {
                obstacle_x -= obstacle_speed;
            }

            /* ----- collision test (axis-aligned bounding boxes) ----- */
            uint8_t dino_top = (uint8_t)(GROUND_Y - DINO_H + dino_y_offset);
            uint8_t obstacle_top = (uint8_t)(GROUND_Y - obstacle_h);

            uint8_t x_overlap = (DINO_X < obstacle_x + OBSTACLE_W) && (DINO_X + DINO_W > obstacle_x);
            uint8_t y_overlap = (dino_top < GROUND_Y) && (dino_top + DINO_H > obstacle_top);

            if (x_overlap && y_overlap) {
                show_game_over(score);
                break; /* restart the run */
            }

            /* ----- draw frame ----- */
            ssd1306_clear();
            ssd1306_draw_hline(0, GROUND_Y, SSD1306_WIDTH);
            ssd1306_fill_rect(DINO_X, dino_top, DINO_W, DINO_H, 1);
            ssd1306_fill_rect(obstacle_x, obstacle_top, OBSTACLE_W, obstacle_h, 1);
            draw_number(2, 0, score, 1);
            ssd1306_display();

            _delay_ms(FRAME_DELAY_MS);
        }
    }

    return 0;
}
