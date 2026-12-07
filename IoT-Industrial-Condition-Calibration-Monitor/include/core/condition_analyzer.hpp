#pragma once
#include "common/types.hpp"
#include <algorithm>
#include <cmath>

namespace iccm {

// Evaluates calibrated sensor readings against configurable thresholds and
// produces the resulting alarm type/severity. Pure/stateless: same inputs
// always produce the same verdict, which makes it trivial to unit test
// without any hardware attached (see tests/test_condition.cpp).
class ConditionAnalyzer {
public:
    struct Thresholds {
        float vibration_peak_limit_g{1.50f};
        float voltage_min_v{1.00f};
        float voltage_max_v{4.50f};
        float temperature_max_c{50.0f};
    };

    ConditionAnalyzer();
    explicit ConditionAnalyzer(Thresholds thresholds);

    void set_thresholds(const Thresholds& t) { thresholds_ = t; }
    const Thresholds& thresholds() const { return thresholds_; }

    static float vibration_peak(const AccelData& a) {
        return std::max({std::fabs(a.x_g), std::fabs(a.y_g), std::fabs(a.z_g)});
    }

    // Returns the highest-priority active alarm, or AlarmType::NONE.
    // Priority order (highest first): SENSOR_FAILURE, HIGH_VIBRATION,
    // HIGH_TEMPERATURE, HIGH_VOLTAGE/LOW_VOLTAGE.
    AlarmType evaluate(const AccelData& accel,
                        const VoltageData& voltage,
                        const EnvironmentData& env,
                        bool any_critical_sensor_failed,
                        float& out_value,
                        float& out_threshold) const;

private:
    Thresholds thresholds_;
};

} // namespace iccm
