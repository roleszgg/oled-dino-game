# OLED Dino Game

A Chrome "Dino"-runner-style game on a 128x64 SSD1306 OLED, written in
AVR C for an ATmega328P (Arduino Uno-class board). Custom I2C (TWI)
driver, a small SSD1306 framebuffer driver, jump physics, scrolling
obstacles with AABB collision detection, score tracking, and a tiny
hand-built 3x5 bitmap font for the score / "GAME OVER" screen.

## Wiring

| Signal | Pin |
|---|---|
| OLED SDA | A4 / PC4 (hardware TWI) |
| OLED SCL | A5 / PC5 (hardware TWI) |
| OLED VCC / GND | 3V3 or 5V (check your module) / GND |
| Jump button | PD2 -> other leg to GND (internal pull-up enabled) |

## Why ATmega328P and not ATmega8

The framebuffer for a 128x64 panel is exactly 1024 bytes — an
ATmega8's entire SRAM, leaving nothing for the stack or game state.
A 328P (2KB SRAM) has enough headroom.

## Build

```sh
avr-gcc -mmcu=atmega328p -DF_CPU=16000000UL -Os -o dino_game.elf i2c.c ssd1306.c dino_game.c
avr-objcopy -O ihex dino_game.elf dino_game.hex
```

Compiled and verified with avr-gcc — 1.7KB flash / 1KB SRAM.

## Files

- `i2c.h` / `i2c.c` — minimal blocking AVR TWI master driver
- `ssd1306.h` / `ssd1306.c` — SSD1306 framebuffer + pixel/rect drawing + display push
- `dino_game.c` — game state, physics, collision, bitmap font, main loop
