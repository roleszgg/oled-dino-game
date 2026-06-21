/*
 * i2c.c - minimal AVR TWI (I2C) master driver
 * ------------------------------------------------------------
 * Polling-based, blocking master implementation: enough for
 * talking to a single SSD1306 OLED on the bus. Not interrupt
 * driven and does not support multi-master arbitration.
 * ------------------------------------------------------------
 */

#ifndef F_CPU
#define F_CPU 16000000UL
#endif

#define F_SCL 400000UL /* 400 kHz fast-mode I2C */

#include <avr/io.h>
#include <util/twi.h>
#include "i2c.h"

void i2c_init(void)
{
    /* TWBR formula: SCL = F_CPU / (16 + 2*TWBR*Prescaler), prescaler = 1 */
    TWSR = 0x00;
    TWBR = ((F_CPU / F_SCL) - 16) / 2;
    TWCR = (1 << TWEN);
}

static void i2c_wait(void)
{
    while (!(TWCR & (1 << TWINT))) {
        /* spin until the current TWI action completes */
    }
}

void i2c_start(uint8_t address_rw)
{
    TWCR = (1 << TWINT) | (1 << TWSTA) | (1 << TWEN);
    i2c_wait();

    TWDR = address_rw;
    TWCR = (1 << TWINT) | (1 << TWEN);
    i2c_wait();
}

void i2c_write(uint8_t data)
{
    TWDR = data;
    TWCR = (1 << TWINT) | (1 << TWEN);
    i2c_wait();
}

void i2c_stop(void)
{
    TWCR = (1 << TWINT) | (1 << TWSTO) | (1 << TWEN);
    while (TWCR & (1 << TWSTO)) {
        /* wait for stop condition to actually be sent */
    }
}
