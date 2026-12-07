#pragma once
#include <cstdint>
#include <string>

namespace iccm {

enum class SensorStatus : uint8_t {
    OK = 0,
    NOT_INITIALIZED,
    READ_ERROR,
    OUT_OF_RANGE,
    FAILED
};

enum class AlarmType : uint8_t {
    NONE = 0,
    HIGH_VIBRATION,
    LOW_VOLTAGE,
    HIGH_VOLTAGE,
    HIGH_TEMPERATURE,
    SENSOR_FAILURE,
    MQTT_DISCONNECTED
};

enum class AlarmSeverity : uint8_t {
    NORMAL = 0,
    WARNING,
    CRITICAL
};

const char* alarm_type_to_string(AlarmType t);
const char* alarm_severity_to_string(AlarmSeverity s);

struct AccelData {
    float x_g{0.0f};
    float y_g{0.0f};
    float z_g{0.0f};
    SensorStatus status{SensorStatus::NOT_INITIALIZED};
};

struct VoltageData {
    float voltage_v{0.0f};
    SensorStatus status{SensorStatus::NOT_INITIALIZED};
};

struct RtcTime {
    uint16_t year{1970};
    uint8_t month{1};
    uint8_t day{1};
    uint8_t hour{0};
    uint8_t minute{0};
    uint8_t second{0};
    SensorStatus status{SensorStatus::NOT_INITIALIZED};

    std::string to_iso8601() const;
    uint64_t to_epoch() const;
};

struct EnvironmentData {
    float temperature_c{0.0f};
    float humidity_percent{0.0f};
    SensorStatus status{SensorStatus::NOT_INITIALIZED};
};

struct Telemetry {
    uint64_t timestamp{0};
    std::string timestamp_iso;

    float accel_x_g{0.0f};
    float accel_y_g{0.0f};
    float accel_z_g{0.0f};
    float vibration_peak_g{0.0f};

    float voltage_v{0.0f};

    float temperature_c{0.0f};
    float humidity_percent{0.0f};

    bool alarm_active{false};
    AlarmType alarm_type{AlarmType::NONE};
    AlarmSeverity alarm_severity{AlarmSeverity::NORMAL};

    uint64_t sample_count{0};
};

struct AlarmEvent {
    std::string device_id;
    uint64_t timestamp{0};
    std::string timestamp_iso;
    bool alarm{false};
    AlarmType type{AlarmType::NONE};
    float value{0.0f};
    float threshold{0.0f};
};

struct Command {
    std::string name;
    bool valid{false};
};

} // namespace iccm
