#pragma once
#include "common/types.hpp"
#include <string>

namespace iccm {

// Applies linear (offset, scale) calibration to raw sensor readings:
//   corrected = (raw - offset) * scale
// Coefficients are loaded from the [calibration] section of iccm.conf so
// they can be re-derived on the bench without recompiling.
class CalibrationManager {
public:
    struct Coefficients {
        float accel_x_offset{0.0f}, accel_x_scale{1.0f};
        float accel_y_offset{0.0f}, accel_y_scale{1.0f};
        float accel_z_offset{0.0f}, accel_z_scale{1.0f};
        float voltage_offset{0.0f}, voltage_scale{1.0f};
    };

    CalibrationManager();
    explicit CalibrationManager(Coefficients coeffs);

    void set_coefficients(const Coefficients& coeffs);
    const Coefficients& coefficients() const { return coeffs_; }

    AccelData apply(const AccelData& raw) const;
    VoltageData apply(const VoltageData& raw) const;

private:
    Coefficients coeffs_;
};

} // namespace iccm
