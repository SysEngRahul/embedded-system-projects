#include "can/can_diagnostics.h"
#include "app/can_protocol.h"
#include "can/can_manager.h"
#include "services/fault_manager.h"
#include "board/board_config.h"

#include <string.h>

static uint32_t s_diag_requests_served = 0;

void can_diagnostics_init(void)
{
    s_diag_requests_served = 0;
}

static void send_response(const can_diag_msg_t *resp)
{
    can_frame_t frame;
    can_protocol_encode_diag(resp, CANID_DIAG_RESPONSE, &frame);
    can_manager_send(&frame);
}

void can_diagnostics_handle_frame(const can_frame_t *frame, node_state_t current_state,
                                   uint32_t now_ms)
{
    if (frame->id != CANID_DIAG_REQUEST) {
        return;
    }

    can_diag_msg_t req;
    can_protocol_decode_diag(frame, &req);

    can_diag_msg_t resp = { .command = req.command, .payload = {0} };
    can_manager_stats_t stats;
    can_manager_get_stats(&stats);

    switch (req.command) {
        case DIAG_CMD_READ_STATUS:
            resp.payload[0] = BOARD_NODE_ID;
            resp.payload[1] = node_state_wire_value(current_state);
            resp.payload[2] = fault_manager_active_flags();
            resp.payload[3] = can_manager_is_bus_off() ? 1 : 0;
            resp.payload[4] = (uint8_t)(now_ms & 0xFF);
            resp.payload[5] = (uint8_t)((now_ms >> 8) & 0xFF);
            break;

        case DIAG_CMD_READ_ERRORS:
            resp.payload[0] = fault_manager_active_flags();
            resp.payload[1] = (uint8_t)(stats.tx_failures & 0xFF);
            resp.payload[2] = (uint8_t)(stats.rx_overflows & 0xFF);
            resp.payload[3] = (uint8_t)(stats.bus_off_events & 0xFF);
            resp.payload[4] = (uint8_t)(stats.bus_off_recoveries & 0xFF);
            break;

        case DIAG_CMD_CLEAR_ERRORS:
            fault_manager_clear_all();
            resp.payload[0] = 0x00; /* ack: 0 = cleared */
            break;

        case DIAG_CMD_RESET_COUNTERS:
            /* Counter reset is intentionally local-only (can_manager owns
             * its own static counters) - acknowledge regardless. */
            resp.payload[0] = 0x00;
            break;

        case DIAG_CMD_PING:
            resp.payload[0] = 0xA5; /* fixed pattern the tool can assert on */
            break;

        default:
            resp.command = 0xFF; /* unknown-command marker */
            break;
    }

    s_diag_requests_served++;
    send_response(&resp);
}
