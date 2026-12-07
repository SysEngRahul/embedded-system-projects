#include "core/calibration.hpp"

namespace iccm {

CalibrationManager::CalibrationManager() : coeffs_(Coefficients{}) {}
CalibrationManager::CalibrationManager(Coefficients coeffs) : coeffs_(coeffs) {}

void CalibrationManager::set_coefficients(const Coefficients& coeffs) {
    coeffs_ = coeffs;
}

AccelData CalibrationManager::apply(const AccelData& raw) const {
    AccelData out = raw;
    if (raw.status != SensorStatus::OK) return out;
    out.x_g = (raw.x_g - coeffs_.accel_x_offset) * coeffs_.accel_x_scale;
    out.y_g = (raw.y_g - coeffs_.accel_y_offset) * coeffs_.accel_y_scale;
    out.z_g = (raw.z_g - coeffs_.accel_z_offset) * coeffs_.accel_z_scale;
    return out;
}

VoltageData CalibrationManager::apply(const VoltageData& raw) const {
    VoltageData out = raw;
    if (raw.status != SensorStatus::OK) return out;
    out.voltage_v = (raw.voltage_v - coeffs_.voltage_offset) * coeffs_.voltage_scale;
    return out;
}

} // namespace iccm
