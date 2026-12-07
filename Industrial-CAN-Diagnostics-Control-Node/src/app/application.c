/**
 * @file application.c
 * @brief See docs/ARCHITECTURE.md for the full block diagram. This file
 *        is intentionally the only place that knows about *all* the
 *        subsystems; each subsystem module only depends on the ones
 *        below it in the stack (see include/ directory layout).
 */
#include "app/application.h"
#include "app/node_state.h"
#include "app/can_protocol.h"

#include "can/can_manager.h"
#include "can/can_diagnostics.h"

#include "services/heartbeat.h"
#include "services/telemetry.h"
#include "services/fault_manager.h"
#include "services/watchdog.h"

#include "board/board_config.h"

#include "pico/stdlib.h"

#include <stdio.h>

/* ---- application state ---- */
static node_state_t s_state = NODE_STATE_BOOT;
static bool          s_motor_running = false;
static uint16_t       s_motor_setpoint_rpm = 0;

static uint32_t s_button_last_change_ms = 0;
static bool      s_button_prev_pressed = false;
#define BUTTON_DEBOUNCE_MS 40

/* ---------------------------------------------------------------------
 * GPIO helpers (LEDs / button)
 * ------------------------------------------------------------------- */
static void gpio_out_init(uint pin, bool initial)
{
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_OUT);
    gpio_put(pin, initial);
}

static void io_init(void)
{
    gpio_out_init(BOARD_PIN_LED_STATUS, 0);
    gpio_out_init(BOARD_PIN_LED_FAULT, 0);

    gpio_init(BOARD_PIN_BUTTON_TRIGGER);
    gpio_set_dir(BOARD_PIN_BUTTON_TRIGGER, GPIO_IN);
    gpio_pull_up(BOARD_PIN_BUTTON_TRIGGER);
}

/** Status LED: solid in OPERATIONAL, blinking in DEGRADED, off/rapid in FAULT. */
static void update_status_led(uint32_t now_ms)
{
    switch (s_state) {
        case NODE_STATE_OPERATIONAL:
            gpio_put(BOARD_PIN_LED_STATUS, 1);
            break;
        case NODE_STATE_DEGRADED:
            gpio_put(BOARD_PIN_LED_STATUS, (now_ms / 250) % 2);
            break;
        case NODE_STATE_FAULT:
        case NODE_STATE_RECOVERY:
            gpio_put(BOARD_PIN_LED_STATUS, (now_ms / 100) % 2);
            break;
        default:
            gpio_put(BOARD_PIN_LED_STATUS, 0);
            break;
    }
    gpio_put(BOARD_PIN_LED_FAULT, fault_manager_has_faults() ? 1 : 0);
}

/**
 * Debounced active-low push button. A short press (< 1s) requests a
 * self-test diagnostic ping; a long press (>= 1s) injects a simulated
 * FAULT_OVERTEMP so the fault handling / recovery path can be exercised
 * on the bench without external test equipment.
 */
static uint32_t s_button_press_start_ms = 0;

static void poll_button(uint32_t now_ms)
{
    bool pressed = !gpio_get(BOARD_PIN_BUTTON_TRIGGER);

    if (pressed != s_button_prev_pressed &&
        (now_ms - s_button_last_change_ms) > BUTTON_DEBOUNCE_MS) {
        s_button_last_change_ms = now_ms;
        s_button_prev_pressed = pressed;

        if (pressed) {
            s_button_press_start_ms = now_ms;
        } else {
            uint32_t held_ms = now_ms - s_button_press_start_ms;
            if (held_ms >= 1000) {
                fault_manager_raise(FAULT_OVERTEMP, now_ms);
            } else {
                can_diag_msg_t ping = { .command = DIAG_CMD_PING, .payload = {0} };
                can_frame_t frame;
                can_protocol_encode_diag(&ping, CANID_DIAG_REQUEST, &frame);
                can_manager_send(&frame);
            }
        }
    }
}

/* ---------------------------------------------------------------------
 * RX dispatch
 * ------------------------------------------------------------------- */
static void handle_control_command(const can_frame_t *frame, uint32_t now_ms)
{
    can_control_t cmd;
    can_protocol_decode_control(frame, &cmd);

    switch (cmd.command) {
        case CTRL_CMD_RUN:
            s_motor_running = true;
            break;
        case CTRL_CMD_STOP:
            s_motor_running = false;
            break;
        case CTRL_CMD_SET_SETPOINT:
            s_motor_setpoint_rpm = cmd.parameter;
            break;
        case CTRL_CMD_FAULT_RESET:
            fault_manager_clear_all();
            break;
        default:
            break;
    }
    (void)now_ms;
}

static void on_rx_frame(const can_frame_t *frame)
{
    uint32_t now_ms = to_ms_since_boot(get_absolute_time());

    switch (frame->id) {
        case CANID_TELEMETRY:
            /* Peer node's telemetry is our liveness signal for the bus. */
            can_watchdog_feed(now_ms);
            break;

        case CANID_HEARTBEAT:
            can_watchdog_feed(now_ms);
            break;

        case CANID_DIAG_REQUEST:
            can_diagnostics_handle_frame(frame, s_state, now_ms);
            break;

        case CANID_CONTROL_CMD:
            handle_control_command(frame, now_ms);
            break;

        case CANID_FAULT:
            /* A peer reported a fault - surface it locally too so an
             * operator watching just this node's LED/heartbeat still
             * sees the bus is unhealthy. */
            fault_manager_raise(FAULT_SENSOR, now_ms);
            break;

        default:
            break;
    }
}

/* ---------------------------------------------------------------------
 * State machine
 * ------------------------------------------------------------------- */
static void update_state_machine(uint32_t now_ms)
{
    bool bus_off  = can_manager_is_bus_off();
    bool any_fault = fault_manager_has_faults();
    bool peer_timeout = can_watchdog_expired(now_ms);

    if (peer_timeout) {
        fault_manager_raise(FAULT_CAN_TIMEOUT, now_ms);
        any_fault = true;
    }

    switch (s_state) {
        case NODE_STATE_BOOT:
        case NODE_STATE_INIT:
            s_state = NODE_STATE_OPERATIONAL;
            break;

        case NODE_STATE_OPERATIONAL:
            if (bus_off) {
                s_state = NODE_STATE_FAULT;
            } else if (any_fault) {
                s_state = NODE_STATE_DEGRADED;
            }
            break;

        case NODE_STATE_DEGRADED:
            if (bus_off) {
                s_state = NODE_STATE_FAULT;
            } else if (!any_fault) {
                s_state = NODE_STATE_OPERATIONAL;
            }
            break;

        case NODE_STATE_FAULT:
            if (!bus_off) {
                s_state = NODE_STATE_RECOVERY;
            }
            break;

        case NODE_STATE_RECOVERY:
            if (!any_fault) {
                s_state = NODE_STATE_OPERATIONAL;
            } else if (bus_off) {
                s_state = NODE_STATE_FAULT;
            } else {
                s_state = NODE_STATE_DEGRADED;
            }
            break;
    }
}

/* ---------------------------------------------------------------------
 * Public API
 * ------------------------------------------------------------------- */
void application_init(void)
{
    stdio_init_all();
    io_init();

    s_state = NODE_STATE_INIT;

    fault_manager_init();
    can_diagnostics_init();
    heartbeat_init();
    telemetry_init();

    mcp2515_status_t rc = can_manager_init();
    uint32_t attempts = 0;
    while (rc != MCP2515_OK) {
        /* CAN bring-up failed (bad wiring, dead crystal, etc). Blink the
         * fault LED fast and keep retrying rather than silently hanging -
         * a real diagnostic node should never boot into a state where it
         * looks "fine" but can't actually talk on the bus. */
        gpio_put(BOARD_PIN_LED_FAULT, attempts % 2);
        sleep_ms(150);
        attempts++;
        rc = can_manager_init();
    }

    can_manager_set_rx_callback(on_rx_frame);
    can_watchdog_init(TELEMETRY_TIMEOUT_MS);
    hw_watchdog_setup(2000); /* 2s hardware watchdog: recovers a locked-up MCU */

    s_state = NODE_STATE_OPERATIONAL;
}

void application_run(void)
{
    for (;;) {
        uint32_t now_ms = to_ms_since_boot(get_absolute_time());

        can_manager_poll();
        fault_manager_poll(now_ms);
        update_state_machine(now_ms);

        poll_button(now_ms);
        update_status_led(now_ms);

        heartbeat_poll(now_ms, s_state, fault_manager_active_flags());

        uint8_t motor_wire_state = s_motor_running ? MOTOR_STATE_RUNNING : MOTOR_STATE_STOPPED;
        if (s_state == NODE_STATE_FAULT) {
            motor_wire_state = MOTOR_STATE_FAULT;
        }
        telemetry_poll(now_ms, motor_wire_state, fault_manager_active_flags());

        hw_watchdog_feed();

#ifndef NDEBUG
        static uint32_t s_last_log_ms = 0;
        if (now_ms - s_last_log_ms >= 2000) {
            s_last_log_ms = now_ms;
            printf("[node %u] state=%s faults=0x%02x motor=%s setpoint=%u rpm\n",
                   (unsigned)BOARD_NODE_ID, node_state_name(s_state),
                   fault_manager_active_flags(),
                   s_motor_running ? "RUN" : "STOP",
                   (unsigned)s_motor_setpoint_rpm);
        }
#endif

        /* Cooperative loop - no blocking sleeps beyond a small yield so
         * the CAN RX path stays responsive to the MCP2515 IRQ flag. */
        sleep_us(500);
    }
}
