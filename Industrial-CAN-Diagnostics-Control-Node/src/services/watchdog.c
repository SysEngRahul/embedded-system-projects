#include "services/watchdog.h"

#if defined(PICO_SDK_VERSION_MAJOR)
#include "hardware/watchdog.h"
#endif

static uint32_t s_last_feed_ms = 0;
static uint32_t s_timeout_ms = 500;
static bool     s_ever_fed = false;

void can_watchdog_init(uint32_t timeout_ms)
{
    s_timeout_ms = timeout_ms;
    s_last_feed_ms = 0;
    s_ever_fed = false;
}

void can_watchdog_feed(uint32_t now_ms)
{
    s_last_feed_ms = now_ms;
    s_ever_fed = true;
}

bool can_watchdog_expired(uint32_t now_ms)
{
    if (!s_ever_fed) {
        return false; /* haven't heard from the peer yet - not a timeout, still booting */
    }
    return (now_ms - s_last_feed_ms) > s_timeout_ms;
}

void hw_watchdog_setup(uint32_t timeout_ms)
{
#if defined(PICO_SDK_VERSION_MAJOR)
    watchdog_enable(timeout_ms, /*pause_on_debug=*/true);
#else
    (void)timeout_ms;
#endif
}

void hw_watchdog_feed(void)
{
#if defined(PICO_SDK_VERSION_MAJOR)
    watchdog_update();
#endif
}
