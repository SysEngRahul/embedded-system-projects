#include "core/condition_analyzer.hpp"
#include <cassert>
#include <cstdio>

using namespace iccm;

int main() {
    ConditionAnalyzer::Thresholds t;
    t.vibration_peak_limit_g = 1.5f;
    t.voltage_min_v = 1.0f;
    t.voltage_max_v = 4.5f;
    t.temperature_max_c = 50.0f;
    ConditionAnalyzer analyzer(t);

    AccelData accel; accel.status = SensorStatus::OK;
    VoltageData volt; volt.status = SensorStatus::OK; volt.voltage_v = 3.3f;
    EnvironmentData env; env.status = SensorStatus::OK; env.temperature_c = 25.0f;

    float value, threshold;

    // Normal case
    accel.x_g = 0.1f; accel.y_g = 0.1f; accel.z_g = 1.0f;
    assert(analyzer.evaluate(accel, volt, env, false, value, threshold) == AlarmType::NONE);

    // High vibration
    accel.z_g = 2.1f;
    assert(analyzer.evaluate(accel, volt, env, false, value, threshold) == AlarmType::HIGH_VIBRATION);
    accel.z_g = 1.0f;

    // High temperature takes priority over voltage when both are out of range
    env.temperature_c = 55.0f;
    volt.voltage_v = 5.0f;
    assert(analyzer.evaluate(accel, volt, env, false, value, threshold) == AlarmType::HIGH_TEMPERATURE);
    env.temperature_c = 25.0f;

    // High / low voltage
    volt.voltage_v = 5.0f;
    assert(analyzer.evaluate(accel, volt, env, false, value, threshold) == AlarmType::HIGH_VOLTAGE);
    volt.voltage_v = 0.5f;
    assert(analyzer.evaluate(accel, volt, env, false, value, threshold) == AlarmType::LOW_VOLTAGE);
    volt.voltage_v = 3.3f;

    // Critical sensor failure overrides everything
    assert(analyzer.evaluate(accel, volt, env, true, value, threshold) == AlarmType::SENSOR_FAILURE);

    std::printf("test_condition: PASS\n");
    return 0;
}
