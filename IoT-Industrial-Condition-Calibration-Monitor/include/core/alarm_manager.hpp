#pragma once
#include "common/types.hpp"
#include <cstdint>

namespace iccm {

// Debounced alarm state machine. A single out-of-range sample does not
// immediately declare an alarm (sensor noise happens); an alarm clears only
// after `clear_debounce` consecutive normal samples, to avoid audible/visual
// "alarm chatter" right at a threshold boundary.
class AlarmManager {
public:
    struct Config {
        int raise_debounce{2};  // consecutive abnormal samples to raise
        int clear_debounce{3};  // consecutive normal samples to clear
    };

    AlarmManager();
    explicit AlarmManager(Config cfg);

    // Feed the latest verdict from ConditionAnalyzer. Returns true if the
    // alarm STATE changed on this call (i.e. worth publishing an MQTT event).
    bool update(AlarmType detected, float value, float threshold);

    bool is_active() const { return active_; }
    AlarmType current_type() const { return active_ ? current_type_ : AlarmType::NONE; }
    AlarmSeverity current_severity() const;
    float last_value() const { return last_value_; }
    float last_threshold() const { return last_threshold_; }

private:
    Config cfg_;
    bool active_{false};
    AlarmType current_type_{AlarmType::NONE};
    AlarmType candidate_type_{AlarmType::NONE};
    int abnormal_count_{0};
    int normal_count_{0};
    float last_value_{0.0f};
    float last_threshold_{0.0f};
};

} // namespace iccm
