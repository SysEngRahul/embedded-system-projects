#include "core/sensor_manager.hpp"
#include "common/logger.hpp"

namespace {
constexpr const char* kTag = "SensorManager";
}

namespace iccm {

SensorManager::SensorManager(Config cfg) : cfg_(std::move(cfg)) {}

bool SensorManager::initialize() {
    if (!bus_.open(cfg_.i2c_bus_path)) {
        LOG_ERROR(kTag, "Failed to open I2C bus -- vibration/voltage/RTC/OLED sensors unavailable");
        return false;
    }

    accel_ = std::make_unique<ADXL345>(bus_, cfg_.adxl345_addr);
    adc_   = std::make_unique<ADS1115>(bus_, cfg_.ads1115_addr);
    rtc_   = std::make_unique<DS3231>(bus_, cfg_.ds3231_addr);
    env_   = std::make_unique<DHT11>(cfg_.dht11_gpio_chip, cfg_.dht11_gpio_line);

    accel_ok_ = accel_->init();
    adc_ok_   = adc_->init();
    rtc_ok_   = rtc_->init();
    env_ok_   = env_->init();

    if (!accel_ok_) LOG_WARN(kTag, "ADXL345 init failed -- vibration monitoring degraded");
    if (!adc_ok_)   LOG_WARN(kTag, "ADS1115 init failed -- voltage monitoring degraded");
    if (!rtc_ok_)   LOG_WARN(kTag, "DS3231 init failed -- timestamps will fall back to system clock");
    if (!env_ok_)   LOG_WARN(kTag, "DHT11 init failed -- environmental monitoring degraded");

    // At least the I2C bus itself must be usable for the node to be useful.
    return accel_ok_ || adc_ok_ || rtc_ok_;
}

bool SensorManager::read_accelerometer(AccelData& data) {
    if (!accel_ok_) {
        data.status = SensorStatus::FAILED;
        return false;
    }
    for (int attempt = 0; attempt <= cfg_.i2c_retry_count; ++attempt) {
        if (accel_->read_accel(data)) return true;
    }
    LOG_WARN(kTag, "ADXL345 read failed after retries");
    return false;
}

bool SensorManager::read_voltage(VoltageData& data) {
    if (!adc_ok_) {
        data.status = SensorStatus::FAILED;
        return false;
    }
    for (int attempt = 0; attempt <= cfg_.i2c_retry_count; ++attempt) {
        if (adc_->read_voltage(cfg_.ads1115_channel, data)) return true;
    }
    LOG_WARN(kTag, "ADS1115 read failed after retries");
    return false;
}

bool SensorManager::read_time(RtcTime& time) {
    if (!rtc_ok_) {
        time.status = SensorStatus::FAILED;
        return false;
    }
    for (int attempt = 0; attempt <= cfg_.i2c_retry_count; ++attempt) {
        if (rtc_->read_time(time)) return true;
    }
    LOG_WARN(kTag, "DS3231 read failed after retries");
    return false;
}

bool SensorManager::read_environment(EnvironmentData& data) {
    if (!env_ok_) {
        data.status = SensorStatus::FAILED;
        return false;
    }
    // DHT11 checksum failures are common and not worth spamming retries for
    // faster than the sensor's own minimum sample interval (~1s).
    return env_->read_environment(data);
}

bool SensorManager::any_critical_sensor_failed() const {
    // Vibration and voltage are considered the "critical" condition-monitoring
    // inputs; DHT11/RTC degrade gracefully without them.
    return !accel_ok_ || !adc_ok_;
}

} // namespace iccm
