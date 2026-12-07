#include "core/alarm_manager.hpp"

namespace iccm {

AlarmManager::AlarmManager() : cfg_(Config{}) {}
AlarmManager::AlarmManager(Config cfg) : cfg_(cfg) {}

bool AlarmManager::update(AlarmType detected, float value, float threshold) {
    bool changed = false;

    if (detected != AlarmType::NONE) {
        normal_count_ = 0;
        if (detected != candidate_type_) {
            candidate_type_ = detected;
            abnormal_count_ = 0;
        }
        ++abnormal_count_;
        last_value_ = value;
        last_threshold_ = threshold;

        if (!active_ && abnormal_count_ >= cfg_.raise_debounce) {
            active_ = true;
            current_type_ = candidate_type_;
            changed = true;
        } else if (active_ && candidate_type_ != current_type_ &&
                   abnormal_count_ >= cfg_.raise_debounce) {
            // Alarm condition changed type while still active (e.g. vibration
            // fault replaced by a voltage fault) -- report as a new event.
            current_type_ = candidate_type_;
            changed = true;
        }
    } else {
        abnormal_count_ = 0;
        candidate_type_ = AlarmType::NONE;
        ++normal_count_;

        if (active_ && normal_count_ >= cfg_.clear_debounce) {
            active_ = false;
            current_type_ = AlarmType::NONE;
            last_value_ = 0.0f;
            last_threshold_ = 0.0f;
            changed = true;
        }
    }

    return changed;
}

AlarmSeverity AlarmManager::current_severity() const {
    if (!active_) return AlarmSeverity::NORMAL;
    switch (current_type_) {
        case AlarmType::SENSOR_FAILURE:
        case AlarmType::MQTT_DISCONNECTED:
            return AlarmSeverity::WARNING;
        default:
            return AlarmSeverity::CRITICAL;
    }
}

} // namespace iccm
