/*
 * i2c.h - minimal AVR TWI (I2C) master driver
 * Target: ATmega328P @ 16 MHz (adjust F_CPU/F_SCL if different)
 */
#ifndef I2C_H
#define I2C_H

#include <stdint.h>

void i2c_init(void);
void i2c_start(uint8_t address_rw);
void i2c_write(uint8_t data);
void i2c_stop(void);

#endif
