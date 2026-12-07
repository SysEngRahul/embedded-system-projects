/**
 * @file can_manager_stub.c
 * @brief Stand-in for src/can/can_manager.c used only by
 *        tests/test_fault_manager.c, so fault_manager's bus-off
 *        detection/backoff/recovery logic can be tested without a real
 *        MCP2515. Test code drives the simulated bus-off state via
 *        can_manager_stub_set_bus_off()/set_recovery_result().
 */
#include "can/can_manager.h"
#include <string.h>

static bool s_bus_off = false;
static bool s_next_recovery_succeeds = true;
static int  s_send_count = 0;
static int  s_recover_call_count = 0;

void can_manager_stub_set_bus_off(bool bus_off) { s_bus_off = bus_off; }
void can_manager_stub_set_recovery_result(bool succeeds) { s_next_recovery_succeeds = succeeds; }
int  can_manager_stub_recover_call_count(void) { return s_recover_call_count; }
int  can_manager_stub_send_count(void) { return s_send_count; }

mcp2515_status_t can_manager_init(void) { return MCP2515_OK; }
void can_manager_set_rx_callback(can_rx_callback_t cb) { (void)cb; }
void can_manager_poll(void) {}
bool can_manager_irq_pending(void) { return false; }

mcp2515_status_t can_manager_send(const can_frame_t *frame)
{
    (void)frame;
    s_send_count++;
    return MCP2515_OK;
}

bool can_manager_is_bus_off(void) { return s_bus_off; }

void can_manager_get_stats(can_manager_stats_t *out)
{
    if (out) {
        memset(out, 0, sizeof(*out));
    }
}

mcp2515_status_t can_manager_recover(void)
{
    s_recover_call_count++;
    if (s_next_recovery_succeeds) {
        s_bus_off = false;
        return MCP2515_OK;
    }
    return MCP2515_ERR_INIT_FAIL;
}
