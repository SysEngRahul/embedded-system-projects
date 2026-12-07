#include "drivers/ads1115.hpp"
#include "common/logger.hpp"
#include <thread>
#include <chrono>

namespace {
constexpr const char* kTag = "ADS1115";

constexpr uint8_t REG_CONVERSION = 0x00;
constexpr uint8_t REG_CONFIG     = 0x01;

// Config register bit fields (see ADS1115 datasheet, Table 8)
constexpr uint16_t CFG_OS_SINGLE      = 0x8000; // start single conversion
constexpr uint16_t CFG_PGA_4_096V     = 0x0200; // +/-4.096V
constexpr uint16_t CFG_MODE_SINGLE    = 0x0100; // single-shot mode
constexpr uint16_t CFG_DR_128SPS      = 0x0080; // 128 samples/sec
constexpr uint16_t CFG_COMP_DISABLE   = 0x0003; // disable comparator

// MUX field for single-ended AIN{n} vs GND (bits 14:12)
uint16_t mux_for_channel(uint8_t ch) {
    switch (ch) {
        case 0: return 0x4000;
        case 1: return 0x5000;
        case 2: return 0x6000;
        case 3: return 0x7000;
        default: return 0x4000;
    }
}
}

namespace iccm {

ADS1115::ADS1115(I2CBus& bus, uint8_t addr) : bus_(bus), addr_(addr) {}

bool ADS1115::init() {
    // ADS1115 has no WHO_AM_I register; treat a successful config write as
    // proof of presence on the bus.
    uint16_t cfg = CFG_PGA_4_096V | CFG_MODE_SINGLE | CFG_DR_128SPS | CFG_COMP_DISABLE;
    uint8_t buf[2] = { static_cast<uint8_t>(cfg >> 8), static_cast<uint8_t>(cfg & 0xFF) };
    if (!bus_.write_bytes(addr_, REG_CONFIG, buf, sizeof(buf))) {
        LOG_ERROR(kTag, "Failed to write initial config (device not responding?)");
        initialized_ = false;
        return false;
    }
    initialized_ = true;
    LOG_INFO(kTag, "Initialized (PGA +/-4.096V, single-shot, 128SPS)");
    return true;
}

bool ADS1115::read_voltage(uint8_t channel, VoltageData& out) {
    if (!initialized_) {
        out.status = SensorStatus::NOT_INITIALIZED;
        return false;
    }
    if (channel > 3) {
        out.status = SensorStatus::OUT_OF_RANGE;
        return false;
    }

    uint16_t cfg = CFG_OS_SINGLE | mux_for_channel(channel) | CFG_PGA_4_096V |
                   CFG_MODE_SINGLE | CFG_DR_128SPS | CFG_COMP_DISABLE;
    uint8_t cfg_buf[2] = { static_cast<uint8_t>(cfg >> 8), static_cast<uint8_t>(cfg & 0xFF) };

    if (!bus_.write_bytes(addr_, REG_CONFIG, cfg_buf, sizeof(cfg_buf))) {
        out.status = SensorStatus::READ_ERROR;
        return false;
    }

    // 128 SPS -> ~7.8ms per conversion; wait with margin.
    std::this_thread::sleep_for(std::chrono::milliseconds(10));

    uint8_t raw[2] = {0};
    if (!bus_.read_bytes(addr_, REG_CONVERSION, raw, sizeof(raw))) {
        out.status = SensorStatus::READ_ERROR;
        return false;
    }

    int16_t raw_value = static_cast<int16_t>((raw[0] << 8) | raw[1]);
    out.voltage_v = raw_value * kLsbVolts;
    out.status = SensorStatus::OK;
    return true;
}

} // namespace iccm
