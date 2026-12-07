/**
 * @file node_state.h
 * @brief Node-level state machine (see docs/ARCHITECTURE.md for the
 *        transition diagram).
 *
 *   BOOT -> INIT -> OPERATIONAL <-> DEGRADED
 *                        |             |
 *                        v             v
 *                      FAULT <-------->+
 *                        |
 *                        v
 *                    RECOVERY -> OPERATIONAL
 */
#ifndef NODE_STATE_H
#define NODE_STATE_H

#include <stdint.h>

typedef enum {
    NODE_STATE_BOOT = 0,
    NODE_STATE_INIT,
    NODE_STATE_OPERATIONAL,
    NODE_STATE_DEGRADED,
    NODE_STATE_FAULT,
    NODE_STATE_RECOVERY,
} node_state_t;

/** Human-readable name, used in heartbeat/log output. */
const char *node_state_name(node_state_t state);

/** Byte value transmitted on the wire in heartbeat frames (0x100). */
static inline uint8_t node_state_wire_value(node_state_t state)
{
    return (uint8_t)state;
}

#endif /* NODE_STATE_H */
