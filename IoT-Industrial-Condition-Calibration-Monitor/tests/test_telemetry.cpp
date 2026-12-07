#include "core/telemetry_manager.hpp"
#include <cassert>
#include <cstdio>

using namespace iccm;

int main() {
    CalibrationManager cal;
    ConditionAnalyzer::Thresholds t;
    t.vibration_peak_limit_g = 1.5f;
    ConditionAnalyzer analyzer(t);
    AlarmManager::Config acfg; acfg.raise_debounce = 1; acfg.clear_debounce = 1;
    AlarmManager alarms(acfg);

    TelemetryManager mgr(cal, analyzer, alarms);

    AccelData accel; accel.status = SensorStatus::OK;
    accel.x_g = 0.1f; accel.y_g = 0.1f; accel.z_g = 1.9f; // exceeds 1.5g
    VoltageData volt; volt.status = SensorStatus::OK; volt.voltage_v = 3.3f;
    EnvironmentData env; env.status = SensorStatus::OK; env.temperature_c = 25.0f;
    RtcTime time; time.status = SensorStatus::OK;
    time.year = 2026; time.month = 9; time.day = 11;
    time.hour = 10; time.minute = 0; time.second = 0;

    Telemetry sample = mgr.build(accel, volt, env, time, false);

    assert(sample.sample_count == 1);
    assert(sample.alarm_active);
    assert(sample.alarm_type == AlarmType::HIGH_VIBRATION);
    assert(sample.timestamp_iso == "2026-09-11T10:00:00");

    std::printf("test_telemetry: PASS\n");
    return 0;
}
