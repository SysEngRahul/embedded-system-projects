#pragma once
#include "common/types.hpp"
#include <string>
#include <cstdint>

namespace iccm {

// DHT11 single-wire temperature/humidity sensor driver.
// NOT an I2C device -- uses a bit-banged single GPIO line via libgpiod.
//
// Timing note: DHT11's protocol relies on microsecond-scale pulse widths.
// Linux is not a real-time OS, so occasional checksum failures under load
// are expected and handled via retry in SensorManager, not treated as a
// hard fault on the first miss.
class DHT11 {
public:
    // chip_name e.g. "gpiochip1", line_offset is the GPIO line number on
    // that chip (see docs/HARDWARE.md for the P9 header mapping used).
    DHT11(std::string chip_name, unsigned int line_offset);
    ~DHT11();

    bool init();
    bool read_environment(EnvironmentData& out);

    bool is_initialized() const { return initialized_; }

private:
    std::string chip_name_;
    unsigned int line_offset_;
    bool initialized_{false};

    // Opaque gpiod handles (pimpl to keep gpiod.h out of the public header)
    struct Impl;
    Impl* impl_{nullptr};
};

} // namespace iccm
