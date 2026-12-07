#include "drivers/ds3231.hpp"
#include "common/logger.hpp"

namespace {
constexpr const char* kTag = "DS3231";
constexpr uint8_t REG_SECONDS = 0x00; // seconds..year occupy 0x00-0x06

inline uint8_t bcd_to_dec(uint8_t bcd) { return (bcd & 0x0F) + ((bcd >> 4) * 10); }
inline uint8_t dec_to_bcd(uint8_t dec) { return ((dec / 10) << 4) | (dec % 10); }
}

namespace iccm {

DS3231::DS3231(I2CBus& bus, uint8_t addr) : bus_(bus), addr_(addr) {}

bool DS3231::init() {
    uint8_t probe = 0;
    if (!bus_.read_reg8(addr_, REG_SECONDS, probe)) {
        LOG_ERROR(kTag, "DS3231 not responding on the bus");
        initialized_ = false;
        return false;
    }
    initialized_ = true;
    LOG_INFO(kTag, "Initialized");
    return true;
}

bool DS3231::read_time(RtcTime& out) {
    if (!initialized_) {
        out.status = SensorStatus::NOT_INITIALIZED;
        return false;
    }

    uint8_t raw[7] = {0};
    if (!bus_.read_bytes(addr_, REG_SECONDS, raw, sizeof(raw))) {
        out.status = SensorStatus::READ_ERROR;
        return false;
    }

    out.second = bcd_to_dec(raw[0] & 0x7F);
    out.minute = bcd_to_dec(raw[1] & 0x7F);

    // Hours register: bit6 = 12/24h mode select. We always configure for 24h,
    // but decode defensively in case the device was left in 12h mode.
    uint8_t hours_raw = raw[2];
    if (hours_raw & 0x40) {
        // 12-hour mode
        bool pm = hours_raw & 0x20;
        uint8_t h = bcd_to_dec(hours_raw & 0x1F);
        if (pm && h != 12) h += 12;
        if (!pm && h == 12) h = 0;
        out.hour = h;
    } else {
        out.hour = bcd_to_dec(hours_raw & 0x3F);
    }

    out.day   = bcd_to_dec(raw[4] & 0x3F);
    out.month = bcd_to_dec(raw[5] & 0x1F);
    out.year  = 2000 + bcd_to_dec(raw[6]);

    out.status = SensorStatus::OK;
    return true;
}

bool DS3231::set_time(const RtcTime& t) {
    if (!initialized_) return false;
    uint8_t buf[7];
    buf[0] = dec_to_bcd(t.second);
    buf[1] = dec_to_bcd(t.minute);
    buf[2] = dec_to_bcd(t.hour); // 24h mode (bit6=0)
    buf[3] = 1; // day-of-week not tracked by this project; fixed placeholder
    buf[4] = dec_to_bcd(t.day);
    buf[5] = dec_to_bcd(t.month);
    buf[6] = dec_to_bcd(static_cast<uint8_t>(t.year - 2000));

    return bus_.write_bytes(addr_, REG_SECONDS, buf, sizeof(buf));
}

} // namespace iccm
