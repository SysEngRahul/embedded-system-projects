/**
 * @file heartbeat.h
 * @brief Periodic 0x100 heartbeat transmission (see can_protocol.h).
 */
#ifndef HEARTBEAT_H
#define HEARTBEAT_H

#include <stdint.h>
#include "app/node_state.h"

void heartbeat_init(void);

/**
 * Call every main-loop iteration. Internally rate-limits itself to
 * HEARTBEAT_PERIOD_MS and transmits a 0x100 frame carrying the current
 * node state, active fault flags and uptime.
 */
void heartbeat_poll(uint32_t now_ms, node_state_t state, uint8_t error_flags);

#endif /* HEARTBEAT_H */
