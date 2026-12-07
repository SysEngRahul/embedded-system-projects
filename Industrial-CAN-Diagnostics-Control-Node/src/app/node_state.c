#include "app/node_state.h"

const char *node_state_name(node_state_t state)
{
    switch (state) {
        case NODE_STATE_BOOT:        return "BOOT";
        case NODE_STATE_INIT:        return "INIT";
        case NODE_STATE_OPERATIONAL: return "OPERATIONAL";
        case NODE_STATE_DEGRADED:    return "DEGRADED";
        case NODE_STATE_FAULT:       return "FAULT";
        case NODE_STATE_RECOVERY:    return "RECOVERY";
        default:                     return "UNKNOWN";
    }
}
