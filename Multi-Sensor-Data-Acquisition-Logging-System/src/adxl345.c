

// adxl345.c
#include "adxl345.h"
#include "config.h"
#include "hardware/spi.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"

// ADXL345 register map
#define REG_DEVID       0x00
#define REG_POWER_CTL   0x2D
#define REG_DATA_FORMAT 0x31
#define REG_DATAX0      0x32

#define READ_BIT  0x80          // bit 7 = 1 → read
#define MULTI_BIT 0x40          // bit 6 = 1 → multi-byte

static void cs_select(void)   { gpio_put(ADXL345_CS, 0); }
static void cs_deselect(void) { gpio_put(ADXL345_CS, 1); }

static void reg_write(uint8_t reg, uint8_t val) {
    uint8_t buf[2] = { reg & 0x3F, val };   // write: bit7=0, bit6=0
    cs_select();
    spi_write_blocking(SPI0_PORT, buf, 2);
    cs_deselect();
}

static void reg_read_multi(uint8_t reg, uint8_t *dst, uint8_t len) {
    uint8_t cmd = READ_BIT | MULTI_BIT | (reg & 0x3F);
    cs_select();
    spi_write_blocking(SPI0_PORT, &cmd, 1);
    spi_read_blocking(SPI0_PORT, 0x00, dst, len);
    cs_deselect();
}

void adxl345_init(void) {
    // SPI0 at 5 MHz, mode 3 (CPOL=1 CPHA=1)
    spi_init(SPI0_PORT, 5 * 1000 * 1000);
    spi_set_format(SPI0_PORT, 8, SPI_CPOL_1, SPI_CPHA_1, SPI_MSB_FIRST);

    gpio_set_function(SPI0_MISO, GPIO_FUNC_SPI);
    gpio_set_function(SPI0_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(SPI0_SCK,  GPIO_FUNC_SPI);

    gpio_init(ADXL345_CS);
    gpio_set_dir(ADXL345_CS, GPIO_OUT);
    gpio_put(ADXL345_CS, 1);       // deselect

    sleep_ms(10);

    // ±4g range, full resolution
    reg_write(REG_DATA_FORMAT, 0x01);
    // Enable measurement mode
    reg_write(REG_POWER_CTL,   0x08);
}

bool adxl345_read(adxl345_data_t *out) {
    uint8_t raw[6];
    reg_read_multi(REG_DATAX0, raw, 6);

    // Each axis: two's complement, LSB first
    out->x = (int16_t)((raw[1] << 8) | raw[0]);
    out->y = (int16_t)((raw[3] << 8) | raw[2]);
    out->z = (int16_t)((raw[5] << 8) | raw[4]);
    return true;
}

bool adxl345_read_devid(uint8_t *devid) {
    uint8_t raw = 0;
    reg_read_multi(REG_DEVID, &raw, 1);
    *devid = raw;
    return true;
}