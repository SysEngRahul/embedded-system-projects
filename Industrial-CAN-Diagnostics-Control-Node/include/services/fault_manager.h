/**
 * @file fault_manager.h
 * @brief Central fault registry: records active faults, drives fault-frame
 *        (0x500) transmission, and triggers MCP2515 bus-off recovery.
 */
#ifndef FAULT_MANAGER_H
#define FAULT_MANAGER_H

#include <stdint.h>
#include <stdbool.h>

void fault_manager_init(void);

/** Raise a fault (bitmask, e.g. FAULT_OVERTEMP). No-op if already active.
 *  Transmits a 0x500 fault frame the first time a given fault is raised. */
void fault_manager_raise(uint8_t fault_bit, uint32_t uptime_ms);

/** Clear a previously raised fault. */
void fault_manager_clear(uint8_t fault_bit);

/** Clear every active fault (used by DIAG_CMD_CLEAR_ERRORS). */
void fault_manager_clear_all(void);

/** Bitmask of all currently active faults (FAULT_* bits OR'd together). */
uint8_t fault_manager_active_flags(void);

bool fault_manager_has_faults(void);

/**
 * Call periodically from the main loop. Watches can_manager's bus-off
 * flag; on transition into bus-off it raises FAULT_BUS_OFF and attempts
 * mcp2515 recovery with a backoff, per docs/ARCHITECTURE.md ("Bus-off
 * recovery").
 */
void fault_manager_poll(uint32_t now_ms);

#endif /* FAULT_MANAGER_H */
