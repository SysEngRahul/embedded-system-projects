// ads1115.c — ADS1115 16-bit ADC driver (I2C0, address 0x48)

#include "ads1115.h"
#include "config.h"
#include "hardware/i2c.h"
#include "pico/stdlib.h"

// ── Register addresses ─────────────────────────────────────────────────────
#define REG_CONVERSION  0x00
#define REG_CONFIG      0x01

// ── Config register ────────────────────────────────────────────────────────
// Bit 15    OS      = 1        start single-shot conversion
// Bits 14:12 MUX   = 100-111  AINx vs GND (set per channel below)
// Bits 11:9  PGA   = 001      ±4.096 V  (0x0200)
// Bit 8      MODE  = 1        single-shot
// Bits 7:5   DR    = 100      128 SPS   (0x0080)
// Bits 4:0   COMP  = 11       disable comparator
//
// Base value (OS=1, PGA=±4.096V, single-shot, 128SPS, comp off):
#define CFG_BASE    0x8300U

// MUX bits for single-ended channels AIN0–AIN3 vs GND
static const uint16_t _mux[4] = {
    0x4000U,    // AIN0
    0x5000U,    // AIN1
    0x6000U,    // AIN2
    0x7000U     // AIN3
};

bool ads1115_init(void) {
    // Probe: write config register address
    uint8_t probe = REG_CONFIG;
    return (i2c_write_blocking(I2C0_PORT, ADS1115_ADDR,
                               &probe, 1, false) == 1);
}

bool ads1115_read_channel(uint8_t ch, int16_t *raw_out) {
    if (ch > 3) return false;

    // Build config word and start conversion
    uint16_t cfg = CFG_BASE | _mux[ch];
    uint8_t  cmd[3] = {
        REG_CONFIG,
        (uint8_t)(cfg >> 8),
        (uint8_t)(cfg & 0xFF)
    };
    if (i2c_write_blocking(I2C0_PORT, ADS1115_ADDR, cmd, 3, false) != 3)
        return false;

    // 128 SPS → conversion takes ~7.8 ms; wait 9 ms for margin
    sleep_ms(9);

    // Point to conversion register
    uint8_t ptr = REG_CONVERSION;
    if (i2c_write_blocking(I2C0_PORT, ADS1115_ADDR, &ptr, 1, true) != 1)
        return false;

    // Read 2 bytes (MSB first)
    uint8_t raw[2];
    if (i2c_read_blocking(I2C0_PORT, ADS1115_ADDR, raw, 2, false) != 2)
        return false;

    *raw_out = (int16_t)((raw[0] << 8) | raw[1]);
    return true;
}