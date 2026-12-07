#pragma once
#include "drivers/i2c_bus.hpp"
#include "common/types.hpp"

namespace iccm {

// ADXL345 3-axis accelerometer driver (I2C, address 0x53 with ALT/SDO tied low).
class ADXL345 {
public:
    explicit ADXL345(I2CBus& bus, uint8_t addr = 0x53);

    // Verifies DEVID (0x00 -> 0xE5), sets +/-4g range, full resolution, enables measurement.
    bool init();

    bool read_accel(AccelData& out);

    bool is_initialized() const { return initialized_; }

private:
    I2CBus& bus_;
    uint8_t addr_;
    bool initialized_{false};

    // LSB -> g conversion factor. At full-resolution mode this is fixed at
    // 3.9 mg/LSB regardless of selected g-range.
    static constexpr float kScaleFactor = 0.0039f;
};

} // namespace iccm
