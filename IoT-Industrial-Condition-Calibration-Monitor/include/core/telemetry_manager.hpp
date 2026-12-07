#pragma once
#include "common/types.hpp"
#include "core/calibration.hpp"
#include "core/condition_analyzer.hpp"
#include "core/alarm_manager.hpp"

namespace iccm {

// Assembles a single Telemetry sample from the latest calibrated sensor
// readings plus the current alarm verdict. Owns the running sample counter.
class TelemetryManager {
public:
    TelemetryManager(CalibrationManager& calibration,
                      ConditionAnalyzer& analyzer,
                      AlarmManager& alarms);

    // raw_* are direct sensor readings; time provides the timestamp.
    // any_critical_sensor_failed comes from SensorManager and short-circuits
    // the condition analysis to a SENSOR_FAILURE alarm.
    Telemetry build(const AccelData& raw_accel,
                     const VoltageData& raw_voltage,
                     const EnvironmentData& env,
                     const RtcTime& time,
                     bool any_critical_sensor_failed);

    uint64_t sample_count() const { return sample_count_; }

private:
    CalibrationManager& calibration_;
    ConditionAnalyzer& analyzer_;
    AlarmManager& alarms_;
    uint64_t sample_count_{0};
};

} // namespace iccm
