/**
 * @file watchdog.h
 * @brief Two distinct watchdog roles, both documented in ARCHITECTURE.md:
 *
 *  1. CAN peer watchdog - tracks the last time we heard 0x200 telemetry
 *     from the peer node; raises FAULT_CAN_TIMEOUT if it goes silent.
 *  2. Hardware watchdog - the RP2350's own watchdog timer, used as a
 *     last-resort recovery from a firmware lock-up (e.g. an SPI bus
 *     stuck waiting forever). Fed once per main-loop iteration.
 */
#ifndef WATCHDOG_H
#define WATCHDOG_H

#include <stdint.h>
#include <stdbool.h>

/* ---- CAN peer watchdog ---- */
void     can_watchdog_init(uint32_t timeout_ms);
void     can_watchdog_feed(uint32_t now_ms);     /**< call on every valid peer telemetry frame */
bool     can_watchdog_expired(uint32_t now_ms);  /**< true once timeout_ms has elapsed with no feed */

/* ---- Hardware watchdog (RP2350 SDK watchdog peripheral) ---- */
void hw_watchdog_setup(uint32_t timeout_ms);
void hw_watchdog_feed(void);

#endif /* WATCHDOG_H */
