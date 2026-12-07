#include "drivers/dht11.hpp"
#include "common/logger.hpp"

#include <gpiod.h>
#include <time.h>
#include <unistd.h>
#include <cstring>

namespace {
constexpr const char* kTag = "DHT11";

inline uint64_t now_us() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return static_cast<uint64_t>(ts.tv_sec) * 1000000ULL + static_cast<uint64_t>(ts.tv_nsec) / 1000ULL;
}

// Busy-waits until the line reaches `level`, or until `timeout_us` elapses.
// Returns elapsed microseconds, or -1 on timeout. Best-effort only: Linux
// user-space GPIO polling cannot guarantee the sub-100us precision the DHT11
// protocol technically wants, which is why this driver is documented as a
// prototype-grade sensor rather than an industrial-grade instrument.
long wait_for_level(gpiod_line* line, int level, uint64_t timeout_us) {
    uint64_t start = now_us();
    while (now_us() - start < timeout_us) {
        int v = gpiod_line_get_value(line);
        if (v == level) {
            return static_cast<long>(now_us() - start);
        }
    }
    return -1;
}
}

namespace iccm {

struct DHT11::Impl {
    gpiod_chip* chip{nullptr};
    gpiod_line* line{nullptr};
};

DHT11::DHT11(std::string chip_name, unsigned int line_offset)
    : chip_name_(std::move(chip_name)), line_offset_(line_offset) {
    impl_ = new Impl();
}

DHT11::~DHT11() {
    if (impl_) {
        if (impl_->line) gpiod_line_release(impl_->line);
        if (impl_->chip) gpiod_chip_close(impl_->chip);
        delete impl_;
    }
}

bool DHT11::init() {
    impl_->chip = gpiod_chip_open_by_name(chip_name_.c_str());
    if (!impl_->chip) {
        LOG_ERROR(kTag, "Failed to open GPIO chip " + chip_name_);
        initialized_ = false;
        return false;
    }
    impl_->line = gpiod_chip_get_line(impl_->chip, line_offset_);
    if (!impl_->line) {
        LOG_ERROR(kTag, "Failed to get GPIO line " + std::to_string(line_offset_));
        initialized_ = false;
        return false;
    }
    initialized_ = true;
    LOG_INFO(kTag, "Initialized on " + chip_name_ + " line " + std::to_string(line_offset_));
    return true;
}

bool DHT11::read_environment(EnvironmentData& out) {
    if (!initialized_) {
        out.status = SensorStatus::NOT_INITIALIZED;
        return false;
    }

    gpiod_line* line = impl_->line;

    // 1. Send start signal: drive low for >= 18ms, then release.
    if (gpiod_line_request_output(line, "iccm-dht11", 1) < 0) {
        out.status = SensorStatus::READ_ERROR;
        return false;
    }
    gpiod_line_set_value(line, 0);
    usleep(20000); // 20ms
    gpiod_line_set_value(line, 1);
    usleep(30); // brief release pulse before switching to input
    gpiod_line_release(line);

    // 2. Switch to input to read the sensor's response and data bits.
    if (gpiod_line_request_input(line, "iccm-dht11") < 0) {
        out.status = SensorStatus::READ_ERROR;
        return false;
    }

    // Sensor pulls low ~80us (ack), then high ~80us, before first data bit.
    if (wait_for_level(line, 0, 200) < 0) { gpiod_line_release(line); out.status = SensorStatus::READ_ERROR; return false; }
    if (wait_for_level(line, 1, 200) < 0) { gpiod_line_release(line); out.status = SensorStatus::READ_ERROR; return false; }
    if (wait_for_level(line, 0, 200) < 0) { gpiod_line_release(line); out.status = SensorStatus::READ_ERROR; return false; }

    uint8_t data[5] = {0, 0, 0, 0, 0};
    for (int bit = 0; bit < 40; ++bit) {
        // Each bit: ~50us low, then a high pulse whose length encodes 0 vs 1.
        if (wait_for_level(line, 1, 150) < 0) {
            gpiod_line_release(line);
            out.status = SensorStatus::READ_ERROR;
            return false;
        }
        long high_us = wait_for_level(line, 0, 150);
        if (high_us < 0) {
            gpiod_line_release(line);
            out.status = SensorStatus::READ_ERROR;
            return false;
        }
        uint8_t bit_val = (high_us > 40) ? 1 : 0; // ~26-28us = 0, ~70us = 1
        data[bit / 8] = static_cast<uint8_t>((data[bit / 8] << 1) | bit_val);
    }

    gpiod_line_release(line);

    uint8_t checksum = static_cast<uint8_t>(data[0] + data[1] + data[2] + data[3]);
    if (checksum != data[4]) {
        LOG_WARN(kTag, "Checksum mismatch, discarding sample");
        out.status = SensorStatus::OUT_OF_RANGE;
        return false;
    }

    // DHT11 resolution: integer humidity/temperature (decimal bytes are 0 on
    // genuine DHT11 hardware; DHT22 uses them but that's a different sensor).
    out.humidity_percent = static_cast<float>(data[0]);
    out.temperature_c = static_cast<float>(data[2]);
    out.status = SensorStatus::OK;
    return true;
}

} // namespace iccm
