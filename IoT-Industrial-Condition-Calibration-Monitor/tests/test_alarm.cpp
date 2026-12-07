#include "core/alarm_manager.hpp"
#include <cassert>
#include <cstdio>

using namespace iccm;

int main() {
    AlarmManager::Config cfg;
    cfg.raise_debounce = 2;
    cfg.clear_debounce = 2;
    AlarmManager mgr(cfg);

    // Single abnormal sample should NOT raise the alarm yet (debounce).
    bool changed = mgr.update(AlarmType::HIGH_VIBRATION, 2.0f, 1.5f);
    assert(!changed);
    assert(!mgr.is_active());

    // Second consecutive abnormal sample raises it.
    changed = mgr.update(AlarmType::HIGH_VIBRATION, 2.1f, 1.5f);
    assert(changed);
    assert(mgr.is_active());
    assert(mgr.current_type() == AlarmType::HIGH_VIBRATION);

    // A single normal sample shouldn't immediately clear it.
    changed = mgr.update(AlarmType::NONE, 0.0f, 0.0f);
    assert(!changed);
    assert(mgr.is_active());

    // Second consecutive normal sample clears it.
    changed = mgr.update(AlarmType::NONE, 0.0f, 0.0f);
    assert(changed);
    assert(!mgr.is_active());

    std::printf("test_alarm: PASS\n");
    return 0;
}
