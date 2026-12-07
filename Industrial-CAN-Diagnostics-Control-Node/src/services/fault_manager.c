#include "services/fault_manager.h"
#include "app/can_protocol.h"
#include "can/can_manager.h"
#include "board/board_config.h"

static uint8_t  s_active_flags = 0;
static bool     s_bus_off_latched = false;
static uint32_t s_recovery_backoff_ms = 200;   /* grows on repeated failure */
static uint32_t s_next_recovery_attempt_ms = 0;

#define RECOVERY_BACKOFF_MAX_MS 5000u

void fault_manager_init(void)
{
    s_active_flags = 0;
    s_bus_off_latched = false;
    s_recovery_backoff_ms = 200;
    s_next_recovery_attempt_ms = 0;
}

static void transmit_fault_frame(uint8_t fault_bit, uint32_t uptime_ms)
{
    can_fault_t f = {
        .fault_code = fault_bit,
        .node_id    = BOARD_NODE_ID,
        .uptime_ms  = uptime_ms,
    };
    can_frame_t frame;
    can_protocol_encode_fault(&f, &frame);
    can_manager_send(&frame);
}

void fault_manager_raise(uint8_t fault_bit, uint32_t uptime_ms)
{
    if (s_active_flags & fault_bit) {
        return; /* already active - don't spam the bus */
    }
    s_active_flags |= fault_bit;
    transmit_fault_frame(fault_bit, uptime_ms);
}

void fault_manager_clear(uint8_t fault_bit)
{
    s_active_flags &= (uint8_t)~fault_bit;
}

void fault_manager_clear_all(void)
{
    s_active_flags = 0;
}

uint8_t fault_manager_active_flags(void)
{
    return s_active_flags;
}

bool fault_manager_has_faults(void)
{
    return s_active_flags != 0;
}

void fault_manager_poll(uint32_t now_ms)
{
    bool bus_off = can_manager_is_bus_off();

    if (bus_off && !s_bus_off_latched) {
        /* Just entered bus-off. */
        s_bus_off_latched = true;
        s_active_flags |= FAULT_BUS_OFF;
        s_recovery_backoff_ms = 200;
        s_next_recovery_attempt_ms = now_ms + s_recovery_backoff_ms;
        /* Can't reliably transmit a fault frame while bus-off, but try -
         * mcp2515_send_any() will simply fail silently until we recover. */
    }

    if (s_bus_off_latched) {
        if ((int32_t)(now_ms - s_next_recovery_attempt_ms) >= 0) {
            mcp2515_status_t rc = can_manager_recover();
            if (rc == MCP2515_OK && !can_manager_is_bus_off()) {
                s_bus_off_latched = false;
                s_active_flags &= (uint8_t)~FAULT_BUS_OFF;
                transmit_fault_frame(0x00, now_ms); /* fault_code 0 = cleared */
            } else {
                /* Exponential backoff, capped, so a persistent bus fault
                 * doesn't spin the MCU re-initialising the controller. */
                s_recovery_backoff_ms *= 2;
                if (s_recovery_backoff_ms > RECOVERY_BACKOFF_MAX_MS) {
                    s_recovery_backoff_ms = RECOVERY_BACKOFF_MAX_MS;
                }
                s_next_recovery_attempt_ms = now_ms + s_recovery_backoff_ms;
            }
        }
    }
}
