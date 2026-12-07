// Minimal assert-based test -- no framework dependency needed for a project
// this size; CTest reports pass/fail via process exit code.
#include "core/calibration.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace iccm;

static bool approx(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) < eps; }

int main() {
    CalibrationManager::Coefficients c;
    c.accel_z_offset = 0.05f;
    c.accel_z_scale = 1.02f;
    c.voltage_offset = -0.03f;
    c.voltage_scale = 1.01f;

    CalibrationManager cal(c);

    AccelData raw;
    raw.x_g = 0.0f; raw.y_g = 0.0f; raw.z_g = 1.05f;
    raw.status = SensorStatus::OK;
    AccelData calibrated = cal.apply(raw);
    float expected_z = (1.05f - 0.05f) * 1.02f;
    assert(approx(calibrated.z_g, expected_z));

    VoltageData rawv;
    rawv.voltage_v = 3.30f;
    rawv.status = SensorStatus::OK;
    VoltageData calv = cal.apply(rawv);
    float expected_v = (3.30f - (-0.03f)) * 1.01f;
    assert(approx(calv.voltage_v, expected_v));

    // Failed reads must pass through unmodified (no fabricated calibration
    // of a value that was never actually read).
    AccelData failed;
    failed.status = SensorStatus::READ_ERROR;
    AccelData calibrated_failed = cal.apply(failed);
    assert(calibrated_failed.status == SensorStatus::READ_ERROR);

    std::printf("test_calibration: PASS\n");
    return 0;
}
