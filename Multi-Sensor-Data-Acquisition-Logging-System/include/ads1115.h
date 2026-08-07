// ads1115.h — ADS1115 16-bit ADC driver
// I2C0, address 0x48 (ADDR pin → GND)
// PGA = ±4.096 V,  1 LSB = 0.125 mV,  single-shot mode

#ifndef ADS1115_H
#define ADS1115_H

#include <stdint.h>
#include <stdbool.h>

// I2C0 must already be initialised before calling these functions.

// Probe device and configure defaults. Returns false if not found.
bool  ads1115_init(void);

// Read one single-ended channel (0–3) vs GND.
// Starts a single-shot conversion, waits ~9 ms, returns raw 16-bit signed value.
// Returns false on I2C error.
bool  ads1115_read_channel(uint8_t ch, int16_t *raw_out);

// Convert raw count to millivolts (PGA ±4.096 V).
// voltage_mV = raw * 0.125
static inline float ads1115_to_mv(int16_t raw) {
    return (float)raw * 0.125f;
}

#endif // ADS1115_H