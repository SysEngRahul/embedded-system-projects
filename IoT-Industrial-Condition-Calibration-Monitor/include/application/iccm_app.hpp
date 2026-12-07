#pragma once
#include "common/config.hpp"
#include "core/sensor_manager.hpp"
#include "core/calibration.hpp"
#include "core/condition_analyzer.hpp"
#include "core/alarm_manager.hpp"
#include "core/telemetry_manager.hpp"
#include "core/local_logger.hpp"
#include "communication/mqtt_client.hpp"
#include "communication/mqtt_topics.hpp"
#include "drivers/ssd1306.hpp"

#include <memory>
#include <atomic>
#include <string>

namespace iccm {

// Top-level application: owns every subsystem and drives the main loop
// described in ARCHITECTURE.md section "Main Program Flow":
//   read sensors -> validate -> calibrate -> analyze -> alarm ->
//   update OLED -> log locally -> publish MQTT -> process commands -> repeat
class IccmApp {
public:
    explicit IccmApp(std::string config_path);

    // Returns false if a fatal init error occurred (e.g. cannot read config).
    // Degraded sensor/MQTT availability is NOT fatal -- see class comment
    // in SensorManager for the edge-first design rationale.
    bool initialize();

    // Blocks running the sample loop until stop() is called (e.g. from a
    // SIGINT/SIGTERM handler installed in main.cpp).
    void run();

    void stop();

private:
    void handle_command(const std::string& payload);
    void update_display(const Telemetry& t);
    void publish_telemetry(const Telemetry& t);
    void publish_alarm_if_changed(const Telemetry& t, bool alarm_changed);

    std::string config_path_;
    Config config_;

    std::string device_id_;
    int sample_period_ms_{1000};

    std::unique_ptr<SensorManager> sensors_;
    std::unique_ptr<CalibrationManager> calibration_;
    std::unique_ptr<ConditionAnalyzer> analyzer_;
    std::unique_ptr<AlarmManager> alarms_;
    std::unique_ptr<TelemetryManager> telemetry_mgr_;
    std::unique_ptr<LocalLogger> local_logger_;
    std::unique_ptr<MqttClient> mqtt_;
    std::unique_ptr<MqttTopics> topics_;

    // Constructed against sensors_->i2c_bus() -- the OLED shares the same
    // physical bus as ADXL345/ADS1115/DS3231, so it is attached after
    // SensorManager has opened the device.
    std::unique_ptr<SSD1306> oled_;

    std::atomic<bool> running_{false};
    std::atomic<bool> force_sample_now_{false};
};

} // namespace iccm
