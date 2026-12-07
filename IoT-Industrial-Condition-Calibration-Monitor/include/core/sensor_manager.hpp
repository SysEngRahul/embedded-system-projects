#pragma once
#include "drivers/i2c_bus.hpp"
#include "drivers/adxl345.hpp"
#include "drivers/ads1115.hpp"
#include "drivers/ds3231.hpp"
#include "drivers/dht11.hpp"
#include "common/types.hpp"
#include <memory>
#include <string>

namespace iccm {

// Owns the shared I2C bus and every physical sensor driver. Presents a
// single, failure-tolerant interface to the rest of the application so
// that ConditionAnalyzer/AlarmManager never need to know about registers,
// buses, or GPIO lines.
class SensorManager {
public:
    struct Config {
        std::string i2c_bus_path;
        uint8_t adxl345_addr{0x53};
        uint8_t ads1115_addr{0x48};
        uint8_t ds3231_addr{0x68};
        uint8_t ads1115_channel{0};
        std::string dht11_gpio_chip{"gpiochip1"};
        unsigned int dht11_gpio_line{28}; // example offset; see docs/HARDWARE.md
        int i2c_retry_count{2};
    };

    explicit SensorManager(Config cfg);

    // Initializes the bus and every sensor. Individual sensor failures are
    // logged and reflected in per-sensor status, but do not abort startup --
    // a stuck DHT11 shouldn't prevent vibration monitoring from running.
    bool initialize();

    bool read_accelerometer(AccelData& data);
    bool read_voltage(VoltageData& data);
    bool read_time(RtcTime& time);
    bool read_environment(EnvironmentData& data);

    bool any_critical_sensor_failed() const;

    // Exposes the shared bus so the application layer can attach peripherals
    // that SensorManager itself doesn't own (e.g. the SSD1306 status OLED).
    I2CBus& i2c_bus() { return bus_; }

private:
    Config cfg_;
    I2CBus bus_;
    std::unique_ptr<ADXL345> accel_;
    std::unique_ptr<ADS1115> adc_;
    std::unique_ptr<DS3231> rtc_;
    std::unique_ptr<DHT11> env_;

    bool accel_ok_{false};
    bool adc_ok_{false};
    bool rtc_ok_{false};
    bool env_ok_{false};
};

} // namespace iccm
