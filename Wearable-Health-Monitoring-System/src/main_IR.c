#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include <stdint.h>
#include "max30100.h"
#include "i2c_utils.h"
//#include "i2c_driver.h"
#define I2C_PORT i2c0
#define SDA_PIN 4
#define SCL_PIN 5
#define MAX30100_ADDR 0x57

// Write register
void write_reg(uint8_t reg, uint8_t data)
{
    uint8_t buf[2] = {reg, data};
    i2c_write_blocking(I2C_PORT, MAX30100_ADDR, buf, 2, false);
}

// Read registers
void read_regs(uint8_t reg, uint8_t *buf, uint8_t len)
{
    i2c_write_blocking(I2C_PORT, MAX30100_ADDR, &reg, 1, true);
    i2c_read_blocking(I2C_PORT, MAX30100_ADDR, buf, len, false);
}

void max30100_init()
{
    printf("Initializing MAX30100...\n");

    // Reset
    write_reg(0x06, 0x40);
    sleep_ms(100);

    // SPO2 mode
    write_reg(0x06, 0x03);

    // SPO2 config (100Hz, 1600us)
    write_reg(0x07, 0x27);
    write_reg(0x09, 0x1F);  // LED current (stronger signal)
    printf("Init done\n");
}

uint16_t read_ir()
{
    uint8_t data[4];

    read_regs(0x05, data, 4);

    uint16_t ir = (data[2] << 8) | data[3];

    return ir;
}

// 🔍 I2C Scanner
void i2c_scan()
{
    printf("Scanning I2C...\n");

    for (int addr = 0; addr < 128; addr++)
    {
        uint8_t dummy;
        int res = i2c_read_blocking(I2C_PORT, addr, &dummy, 1, false);

        if (res >= 0)
        {
            printf("Found device at 0x%X\n", addr);
        }
    }
}

int main()
{
    stdio_init_all();
    sleep_ms(2000);

    printf("MAX30100 Test Start\n");

    // Init I2C
    i2c_init(I2C_PORT, 100 * 1000);
    gpio_set_function(SDA_PIN, GPIO_FUNC_I2C);
    gpio_set_function(SCL_PIN, GPIO_FUNC_I2C);
    gpio_pull_up(SDA_PIN);
    gpio_pull_up(SCL_PIN);

    sleep_ms(500);

    // Scan bus
    i2c_scan();

    // Init sensor
    max30100_init();

    while (1)
    {
        uint16_t ir = read_ir();

        printf("IR: %d\n", ir);

        sleep_ms(500);
    }
}
