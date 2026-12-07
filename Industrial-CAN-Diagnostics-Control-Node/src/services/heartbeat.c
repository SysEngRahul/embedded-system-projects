#include "services/heartbeat.h"
#include "app/can_protocol.h"
#include "can/can_manager.h"
#include "board/board_config.h"

static uint32_t s_last_sent_ms = 0;
static bool     s_first = true;

void heartbeat_init(void)
{
    s_last_sent_ms = 0;
    s_first = true;
}

void heartbeat_poll(uint32_t now_ms, node_state_t state, uint8_t error_flags)
{
    if (!s_first && (now_ms - s_last_sent_ms) < HEARTBEAT_PERIOD_MS) {
        return;
    }
    s_first = false;
    s_last_sent_ms = now_ms;

    can_heartbeat_t hb = {
        .node_id     = BOARD_NODE_ID,
        .state       = node_state_wire_value(state),
        .error_flags = error_flags,
        .uptime_ms   = now_ms,
    };
    can_frame_t frame;
    can_protocol_encode_heartbeat(&hb, &frame);
    can_manager_send(&frame);
}
