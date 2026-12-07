#include "core/condition_analyzer.hpp"

namespace iccm {

ConditionAnalyzer::ConditionAnalyzer() : thresholds_(Thresholds{}) {}
ConditionAnalyzer::ConditionAnalyzer(Thresholds thresholds) : thresholds_(thresholds) {}

AlarmType ConditionAnalyzer::evaluate(const AccelData& accel,
                                       const VoltageData& voltage,
                                       const EnvironmentData& env,
                                       bool any_critical_sensor_failed,
                                       float& out_value,
                                       float& out_threshold) const {
    if (any_critical_sensor_failed) {
        out_value = 0.0f;
        out_threshold = 0.0f;
        return AlarmType::SENSOR_FAILURE;
    }

    if (accel.status == SensorStatus::OK) {
        float peak = vibration_peak(accel);
        if (peak > thresholds_.vibration_peak_limit_g) {
            out_value = peak;
            out_threshold = thresholds_.vibration_peak_limit_g;
            return AlarmType::HIGH_VIBRATION;
        }
    }

    if (env.status == SensorStatus::OK) {
        if (env.temperature_c > thresholds_.temperature_max_c) {
            out_value = env.temperature_c;
            out_threshold = thresholds_.temperature_max_c;
            return AlarmType::HIGH_TEMPERATURE;
        }
    }

    if (voltage.status == SensorStatus::OK) {
        if (voltage.voltage_v > thresholds_.voltage_max_v) {
            out_value = voltage.voltage_v;
            out_threshold = thresholds_.voltage_max_v;
            return AlarmType::HIGH_VOLTAGE;
        }
        if (voltage.voltage_v < thresholds_.voltage_min_v) {
            out_value = voltage.voltage_v;
            out_threshold = thresholds_.voltage_min_v;
            return AlarmType::LOW_VOLTAGE;
        }
    }

    out_value = 0.0f;
    out_threshold = 0.0f;
    return AlarmType::NONE;
}

} // namespace iccm
