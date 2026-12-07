#include "drivers/adxl345.hpp"
#include "common/logger.hpp"
#include <cstdint>

namespace {
constexpr const char* kTag = "ADXL345";

// Register map
constexpr uint8_t REG_DEVID        = 0x00;
constexpr uint8_t REG_POWER_CTL    = 0x2D;
constexpr uint8_t REG_DATA_FORMAT  = 0x31;
constexpr uint8_t REG_DATAX0       = 0x32;

constexpr uint8_t DEVID_EXPECTED   = 0xE5;

// POWER_CTL bits
constexpr uint8_t POWER_CTL_MEASURE = 0x08;

// DATA_FORMAT bits: full resolution, +/-4g range
constexpr uint8_t DATA_FORMAT_FULL_RES = 0x08;
constexpr uint8_t DATA_FORMAT_RANGE_4G = 0x01;
}

namespace iccm {

ADXL345::ADXL345(I2CBus& bus, uint8_t addr) : bus_(bus), addr_(addr) {}

bool ADXL345::init() {
    uint8_t devid = 0;
    if (!bus_.read_reg8(addr_, REG_DEVID, devid)) {
        LOG_ERROR(kTag, "Failed to read DEVID");
        initialized_ = false;
        return false;
    }
    if (devid != DEVID_EXPECTED) {
        LOG_ERROR(kTag, "Unexpected DEVID");
        initialized_ = false;
        return false;
    }

    if (!bus_.write_reg8(addr_, REG_DATA_FORMAT, DATA_FORMAT_FULL_RES | DATA_FORMAT_RANGE_4G)) {
        LOG_ERROR(kTag, "Failed to set DATA_FORMAT");
        initialized_ = false;
        return false;
    }

    if (!bus_.write_reg8(addr_, REG_POWER_CTL, POWER_CTL_MEASURE)) {
        LOG_ERROR(kTag, "Failed to enable measurement mode");
        initialized_ = false;
        return false;
    }

    initialized_ = true;
    LOG_INFO(kTag, "Initialized (DEVID OK, +/-4g, full resolution)");
    return true;
}

bool ADXL345::read_accel(AccelData& out) {
    if (!initialized_) {
        out.status = SensorStatus::NOT_INITIALIZED;
        return false;
    }

    uint8_t raw[6] = {0};
    if (!bus_.read_bytes(addr_, REG_DATAX0, raw, sizeof(raw))) {
        out.status = SensorStatus::READ_ERROR;
        return false;
    }

    int16_t x_raw = static_cast<int16_t>((raw[1] << 8) | raw[0]);
    int16_t y_raw = static_cast<int16_t>((raw[3] << 8) | raw[2]);
    int16_t z_raw = static_cast<int16_t>((raw[5] << 8) | raw[4]);

    out.x_g = x_raw * kScaleFactor;
    out.y_g = y_raw * kScaleFactor;
    out.z_g = z_raw * kScaleFactor;
    out.status = SensorStatus::OK;
    return true;
}

} // namespace iccm
