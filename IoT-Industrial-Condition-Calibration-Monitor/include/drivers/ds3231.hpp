#pragma once
#include "drivers/i2c_bus.hpp"
#include "common/types.hpp"

namespace iccm {

// DS3231 precision RTC driver (I2C address 0x68).
// Used as the authoritative timestamp source for telemetry, independent of
// whatever the BBB's system clock happens to think ("the system clock reset
// to 1970 because there was no battery-backed RTC" is not a debugging story
// we want to have in an industrial deployment).
class DS3231 {
public:
    explicit DS3231(I2CBus& bus, uint8_t addr = 0x68);

    // Confirms the device responds; does not modify device state.
    bool init();

    bool read_time(RtcTime& out);

    // Sets the RTC clock. Useful for initial provisioning (e.g. from NTP once).
    bool set_time(const RtcTime& t);

    bool is_initialized() const { return initialized_; }

private:
    I2CBus& bus_;
    uint8_t addr_;
    bool initialized_{false};
};

} // namespace iccm
