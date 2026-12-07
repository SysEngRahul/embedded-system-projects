#include "core/telemetry_manager.hpp"
#include <chrono>

namespace iccm {

TelemetryManager::TelemetryManager(CalibrationManager& calibration,
                                    ConditionAnalyzer& analyzer,
                                    AlarmManager& alarms)
    : calibration_(calibration), analyzer_(analyzer), alarms_(alarms) {}

Telemetry TelemetryManager::build(const AccelData& raw_accel,
                                   const VoltageData& raw_voltage,
                                   const EnvironmentData& env,
                                   const RtcTime& time,
                                   bool any_critical_sensor_failed) {
    AccelData accel = calibration_.apply(raw_accel);
    VoltageData voltage = calibration_.apply(raw_voltage);

    float value = 0.0f, threshold = 0.0f;
    AlarmType detected = analyzer_.evaluate(accel, voltage, env,
                                             any_critical_sensor_failed,
                                             value, threshold);
    alarms_.update(detected, value, threshold);

    Telemetry t;
    ++sample_count_;
    t.sample_count = sample_count_;

    if (time.status == SensorStatus::OK) {
        t.timestamp = time.to_epoch();
        t.timestamp_iso = time.to_iso8601();
    } else {
        // Fall back to system clock if the RTC is unavailable, so telemetry
        // still carries a usable (if less authoritative) timestamp.
        auto now = std::chrono::system_clock::now();
        t.timestamp = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::seconds>(now.time_since_epoch()).count());
        t.timestamp_iso = ""; // populated by telemetry_json from t.timestamp if empty
    }

    if (accel.status == SensorStatus::OK) {
        t.accel_x_g = accel.x_g;
        t.accel_y_g = accel.y_g;
        t.accel_z_g = accel.z_g;
        t.vibration_peak_g = ConditionAnalyzer::vibration_peak(accel);
    }

    if (voltage.status == SensorStatus::OK) {
        t.voltage_v = voltage.voltage_v;
    }

    if (env.status == SensorStatus::OK) {
        t.temperature_c = env.temperature_c;
        t.humidity_percent = env.humidity_percent;
    }

    t.alarm_active = alarms_.is_active();
    t.alarm_type = alarms_.current_type();
    t.alarm_severity = alarms_.current_severity();

    return t;
}

} // namespace iccm
