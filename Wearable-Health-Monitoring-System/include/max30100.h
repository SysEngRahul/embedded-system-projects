#ifndef MAX30100_H
#define MAX30100_H

#include <stdint.h>
#include <stdbool.h>

#define I2C_PORT        i2c0
#define SDA_PIN         4
#define SCL_PIN         5

#define MAX30100_ADDR   0x57

#define REG_MODE_CONFIG 0x06
#define REG_SPO2_CONFIG 0x07
#define REG_LED_CONFIG  0x09
#define REG_FIFO_DATA   0x05

void max30100_init(void);

void write_reg(uint8_t reg, uint8_t value);

void read_regs(uint8_t reg, uint8_t *buffer, uint8_t len);

void read_fifo(uint16_t *ir, uint16_t *red);

uint16_t read_ir(void);

#endif
