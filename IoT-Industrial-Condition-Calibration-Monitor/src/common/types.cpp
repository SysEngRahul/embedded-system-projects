#include "common/types.hpp"
#include <cstdio>
#include <ctime>

namespace iccm {

const char* alarm_type_to_string(AlarmType t) {
    switch (t) {
        case AlarmType::NONE:              return "NONE";
        case AlarmType::HIGH_VIBRATION:    return "HIGH_VIBRATION";
        case AlarmType::LOW_VOLTAGE:       return "LOW_VOLTAGE";
        case AlarmType::HIGH_VOLTAGE:      return "HIGH_VOLTAGE";
        case AlarmType::HIGH_TEMPERATURE:  return "HIGH_TEMPERATURE";
        case AlarmType::SENSOR_FAILURE:    return "SENSOR_FAILURE";
        case AlarmType::MQTT_DISCONNECTED: return "MQTT_DISCONNECTED";
    }
    return "UNKNOWN";
}

const char* alarm_severity_to_string(AlarmSeverity s) {
    switch (s) {
        case AlarmSeverity::NORMAL:   return "NORMAL";
        case AlarmSeverity::WARNING:  return "WARNING";
        case AlarmSeverity::CRITICAL: return "CRITICAL";
    }
    return "UNKNOWN";
}

std::string RtcTime::to_iso8601() const {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04u-%02u-%02uT%02u:%02u:%02u",
                  year, month, day, hour, minute, second);
    return std::string(buf);
}

uint64_t RtcTime::to_epoch() const {
    std::tm tm_val{};
    tm_val.tm_year = year - 1900;
    tm_val.tm_mon  = month - 1;
    tm_val.tm_mday = day;
    tm_val.tm_hour = hour;
    tm_val.tm_min  = minute;
    tm_val.tm_sec  = second;
    tm_val.tm_isdst = 0;
    // timegm treats the struct as UTC (DS3231 kept as UTC in this project)
    time_t t = timegm(&tm_val);
    if (t < 0) return 0;
    return static_cast<uint64_t>(t);
}

} // namespace iccm
