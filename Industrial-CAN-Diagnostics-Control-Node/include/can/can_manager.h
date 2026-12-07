/**
 * @file can_manager.h
 * @brief Mid-layer that owns the MCP2515 instance: bring-up, the
 *        interrupt-driven RX path, TX queuing/retry, and bus-off
 *        detection/recovery. Application services (heartbeat, telemetry,
 *        diagnostics) sit on top of this and never touch the MCP2515
 *        driver directly.
 */
#ifndef CAN_MANAGER_H
#define CAN_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "can/can_frame.h"
#include "drivers/mcp2515.h"

/** Callback invoked from can_manager_poll() for every received frame. */
typedef void (*can_rx_callback_t)(const can_frame_t *frame);

typedef struct {
    uint32_t frames_sent;
    uint32_t frames_received;
    uint32_t tx_failures;
    uint32_t rx_overflows;
    uint32_t bus_off_events;
    uint32_t bus_off_recoveries;
} can_manager_stats_t;

/** Bring up SPI + MCP2515, install the GPIO IRQ handler, enter NORMAL mode. */
mcp2515_status_t can_manager_init(void);

/** Register the function called for every frame drained from the RX path. */
void can_manager_set_rx_callback(can_rx_callback_t cb);

/**
 * Must be called regularly from the main loop (not from an ISR context).
 * Drains any pending RX frames (invoking the RX callback for each),
 * checks EFLG for bus-off / error-passive / overflow conditions and
 * updates statistics. Cheap to call every loop iteration.
 */
void can_manager_poll(void);

/** Queue-and-send a frame on any free TX buffer. */
mcp2515_status_t can_manager_send(const can_frame_t *frame);

/** True once the ISR has flagged unread activity (used to avoid busy-polling). */
bool can_manager_irq_pending(void);

/** Current bus-off state, refreshed by can_manager_poll(). */
bool can_manager_is_bus_off(void);

/** Snapshot of running counters, for the diagnostics/heartbeat services. */
void can_manager_get_stats(can_manager_stats_t *out);

/**
 * Re-initialise the MCP2515 and clear the local bus-off latch. Called by
 * fault_manager when it decides to attempt bus-off recovery.
 */
mcp2515_status_t can_manager_recover(void);

#endif /* CAN_MANAGER_H */
