#include "application/iccm_app.hpp"
#include "common/logger.hpp"
#include "common/constants.hpp"
#include "communication/telemetry_json.hpp"

#include <thread>
#include <chrono>

namespace {
constexpr const char* kTag = "IccmApp";
}

namespace iccm {

IccmApp::IccmApp(std::string config_path) : config_path_(std::move(config_path)) {}

bool IccmApp::initialize() {
    if (!config_.load(config_path_)) {
        LOG_ERROR(kTag, "Config load failed -- cannot continue");
        return false;
    }

    device_id_ = config_.get_string("system", "device_id", "bbb-iccm-01");
    sample_period_ms_ = config_.get_int("system", "sample_period_ms",
                                         constants::kDefaultSamplePeriodMs);

    // --- Sensors -----------------------------------------------------
    SensorManager::Config sensor_cfg;
    sensor_cfg.i2c_bus_path = config_.get_string("system", "i2c_bus", constants::kDefaultI2cBusPath);
    sensor_cfg.dht11_gpio_chip = config_.get_string("system", "dht11_gpio_chip", "gpiochip1");
    sensor_cfg.dht11_gpio_line = static_cast<unsigned int>(
        config_.get_int("system", "dht11_gpio_line", 28));
    sensors_ = std::make_unique<SensorManager>(sensor_cfg);
    bool sensors_ok = sensors_->initialize();
    if (!sensors_ok) {
        LOG_ERROR(kTag, "No usable sensors on the I2C bus -- check wiring/overlay");
        // Not fatal: we still bring up MQTT/logging so status/diagnostics are
        // visible remotely even on a dead node.
    }

    // --- Calibration ---------------------------------------------------
    CalibrationManager::Coefficients coeffs;
    coeffs.accel_x_offset = config_.get_float("calibration", "accel_x_offset", 0.0f);
    coeffs.accel_x_scale  = config_.get_float("calibration", "accel_x_scale", 1.0f);
    coeffs.accel_y_offset = config_.get_float("calibration", "accel_y_offset", 0.0f);
    coeffs.accel_y_scale  = config_.get_float("calibration", "accel_y_scale", 1.0f);
    coeffs.accel_z_offset = config_.get_float("calibration", "accel_z_offset", 0.0f);
    coeffs.accel_z_scale  = config_.get_float("calibration", "accel_z_scale", 1.0f);
    coeffs.voltage_offset = config_.get_float("calibration", "voltage_offset", 0.0f);
    coeffs.voltage_scale  = config_.get_float("calibration", "voltage_scale", 1.0f);
    calibration_ = std::make_unique<CalibrationManager>(coeffs);

    // --- Thresholds ------------------------------------------------------
    ConditionAnalyzer::Thresholds thr;
    thr.vibration_peak_limit_g = config_.get_float("vibration", "peak_limit_g", 1.50f);
    thr.voltage_min_v = config_.get_float("voltage", "minimum_v", 1.00f);
    thr.voltage_max_v = config_.get_float("voltage", "maximum_v", 4.50f);
    thr.temperature_max_c = config_.get_float("temperature", "maximum_c", 50.0f);
    analyzer_ = std::make_unique<ConditionAnalyzer>(thr);

    AlarmManager::Config alarm_cfg;
    alarm_cfg.raise_debounce = config_.get_int("alarm", "raise_debounce", 2);
    alarm_cfg.clear_debounce = config_.get_int("alarm", "clear_debounce", 3);
    alarms_ = std::make_unique<AlarmManager>(alarm_cfg);

    telemetry_mgr_ = std::make_unique<TelemetryManager>(*calibration_, *analyzer_, *alarms_);

    // --- Local logging ---------------------------------------------------
    local_logger_ = std::make_unique<LocalLogger>(
        config_.get_string("system", "log_csv_path", constants::kDefaultLogCsvPath));
    local_logger_->init();

    // --- OLED (shares the sensor bus) ------------------------------------
    if (sensors_ok) {
        oled_ = std::make_unique<SSD1306>(sensors_->i2c_bus());
        if (!oled_->init()) {
            LOG_WARN(kTag, "SSD1306 init failed -- local display unavailable");
        }
    }

    // --- MQTT --------------------------------------------------------------
    topics_ = std::make_unique<MqttTopics>(device_id_);

    MqttClient::Config mqtt_cfg;
    mqtt_cfg.host = config_.get_string("mqtt", "host", constants::kDefaultMqttHost);
    mqtt_cfg.port = config_.get_int("mqtt", "port", constants::kDefaultMqttPort);
    mqtt_cfg.client_id = device_id_;
    mqtt_cfg.keepalive_sec = config_.get_int("mqtt", "keepalive_sec", constants::kDefaultKeepaliveSec);
    mqtt_cfg.status_topic = topics_->status;
    mqtt_cfg.command_topic = topics_->command;
    mqtt_cfg.username = config_.get_string("mqtt", "username", "");
    mqtt_cfg.password = config_.get_string("mqtt", "password", "");

    mqtt_ = std::make_unique<MqttClient>(mqtt_cfg);
    mqtt_->set_command_callback([this](const std::string& payload) { handle_command(payload); });
    if (!mqtt_->connect()) {
        LOG_WARN(kTag, "MQTT initial connect failed -- continuing in local-only mode; "
                        "background reconnect is active");
    }

    LOG_INFO(kTag, "ICCM initialized: device_id=" + device_id_ +
                        " sample_period_ms=" + std::to_string(sample_period_ms_));
    return true;
}

void IccmApp::handle_command(const std::string& payload) {
    Command cmd = telemetry_json::parse_command(payload);
    if (!cmd.valid) {
        LOG_WARN(kTag, "Ignoring malformed command payload");
        return;
    }
    LOG_INFO(kTag, "Received command: " + cmd.name);

    if (cmd.name == "clear_alarm") {
        // Force the debounce state back to normal. A real "clear" only makes
        // sense once the underlying condition is actually gone; this command
        // resets alarm bookkeeping so a technician can acknowledge and let
        // it re-trigger if the condition persists, rather than silencing it
        // indefinitely.
        alarms_ = std::make_unique<AlarmManager>();
        telemetry_mgr_ = std::make_unique<TelemetryManager>(*calibration_, *analyzer_, *alarms_);
        LOG_INFO(kTag, "Alarm state cleared by remote command");
    } else if (cmd.name == "sample_now") {
        force_sample_now_.store(true);
    } else {
        LOG_WARN(kTag, "Unknown command: " + cmd.name);
    }
}

void IccmApp::update_display(const Telemetry& t) {
    if (!oled_ || !oled_->is_initialized()) return;

    oled_->clear();
    oled_->draw_text(0, 0, "ICCM NODE");
    oled_->draw_text(0, 1, "----------------");

    if (t.alarm_active) {
        oled_->draw_text(0, 2, "!!! ALARM !!!");
        oled_->draw_text(0, 3, alarm_type_to_string(t.alarm_type));
    } else {
        oled_->draw_text(0, 2, "STATUS: NORMAL");
    }

    char line[32];
    std::snprintf(line, sizeof(line), "VIB: %.2FG", t.vibration_peak_g);
    oled_->draw_text(0, 4, line);
    std::snprintf(line, sizeof(line), "VOLT: %.2FV", t.voltage_v);
    oled_->draw_text(0, 5, line);
    std::snprintf(line, sizeof(line), "TEMP: %.1FC", t.temperature_c);
    oled_->draw_text(0, 6, line);

    oled_->draw_text(0, 7, mqtt_->is_connected() ? "MQTT: ONLINE" : "MQTT: OFFLINE");

    oled_->update();
}

void IccmApp::publish_telemetry(const Telemetry& t) {
    if (!mqtt_ || !mqtt_->is_connected()) return; // local log already captured it
    std::string payload = telemetry_json::to_json(device_id_, t);
    mqtt_->publish(topics_->telemetry, payload, /*qos=*/0, /*retain=*/false);
}

void IccmApp::publish_alarm_if_changed(const Telemetry& t, bool alarm_changed) {
    if (!alarm_changed) return;

    AlarmEvent event;
    event.device_id = device_id_;
    event.timestamp = t.timestamp;
    event.timestamp_iso = t.timestamp_iso;
    event.alarm = t.alarm_active;
    event.type = t.alarm_type;
    event.value = alarms_->last_value();
    event.threshold = alarms_->last_threshold();

    std::string payload = telemetry_json::to_json(event);
    LOG_INFO(kTag, std::string(event.alarm ? "ALARM RAISED: " : "ALARM CLEARED: ") +
                        alarm_type_to_string(event.type));

    if (mqtt_) {
        // Alarms use QoS 1: an occasional duplicate delivery is acceptable,
        // a silently dropped alarm is not.
        mqtt_->publish(topics_->alarm, payload, /*qos=*/1, /*retain=*/false);
    }
}

void IccmApp::run() {
    running_.store(true);
    LOG_INFO(kTag, "Entering main loop");

    while (running_.load()) {
        auto loop_start = std::chrono::steady_clock::now();

        AccelData raw_accel;
        VoltageData raw_voltage;
        EnvironmentData env;
        RtcTime time;

        sensors_->read_time(time);
        sensors_->read_accelerometer(raw_accel);
        sensors_->read_voltage(raw_voltage);
        sensors_->read_environment(env);

        bool critical_failed = sensors_->any_critical_sensor_failed();
        bool was_active = alarms_->is_active();
        AlarmType prev_type = alarms_->current_type();

        Telemetry t = telemetry_mgr_->build(raw_accel, raw_voltage, env, time, critical_failed);

        bool alarm_changed = (alarms_->is_active() != was_active) ||
                              (alarms_->current_type() != prev_type);

        update_display(t);
        local_logger_->log(t);
        publish_telemetry(t);
        publish_alarm_if_changed(t, alarm_changed);

        force_sample_now_.store(false);

        auto elapsed = std::chrono::steady_clock::now() - loop_start;
        auto target = std::chrono::milliseconds(sample_period_ms_);
        if (elapsed < target) {
            // Sleep in short slices so a "sample_now" command or stop()
            // request is honored promptly instead of waiting out a full
            // 1-second period.
            auto remaining = target - elapsed;
            auto slept = std::chrono::milliseconds(0);
            const auto slice = std::chrono::milliseconds(50);
            while (slept < remaining && running_.load() && !force_sample_now_.load()) {
                std::this_thread::sleep_for(slice);
                slept += slice;
            }
        }
    }

    LOG_INFO(kTag, "Main loop stopped");
}

void IccmApp::stop() {
    running_.store(false);
    if (mqtt_) mqtt_->disconnect();
}

} // namespace iccm
