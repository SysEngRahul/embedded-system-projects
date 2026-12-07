#pragma once
#include "drivers/i2c_bus.hpp"
#include "common/types.hpp"

namespace iccm {

// ADS1115 16-bit I2C ADC driver (address 0x48 with ADDR tied to GND).
// Single-ended conversions on AIN0..AIN3, +/-4.096V PGA range by default,
// which safely covers a 0-3.3V analog telemetry source.
class ADS1115 {
public:
    explicit ADS1115(I2CBus& bus, uint8_t addr = 0x48);

    bool init();

    // channel: 0..3 (AIN0..AIN3), single-ended vs GND
    bool read_voltage(uint8_t channel, VoltageData& out);

    bool is_initialized() const { return initialized_; }

private:
    I2CBus& bus_;
    uint8_t addr_;
    bool initialized_{false};

    // LSB size for +/-4.096V full-scale range (FSR / 32768)
    static constexpr float kLsbVolts = 4.096f / 32768.0f;
};

} // namespace iccm
