/**
 * @file can_manager.c
 *
 * RX flow (per docs/ARCHITECTURE.md):
 *   CAN bus -> TJA1050 -> MCP2515 RX buffer -> MCP2515 INT (GPIO IRQ)
 *   -> short ISR sets a flag -> can_manager_poll() (main loop) performs
 *   the actual SPI read and application dispatch.
 *
 * The ISR intentionally does no SPI work: SPI transactions are too slow
 * and non-deterministic to run safely inside an interrupt context, so we
 * only set `s_irq_flag` there and do the real work from the main loop.
 */
#include "can/can_manager.h"
#include "board/board_config.h"

#include "hardware/gpio.h"

#include <stddef.h>

static volatile bool         s_irq_flag = false;
static can_rx_callback_t     s_rx_cb = NULL;
static can_manager_stats_t   s_stats;
static bool                  s_bus_off = false;

/* ---- GPIO ISR: kept minimal on purpose (see file header) ---- */
static void mcp2515_irq_handler(uint gpio, uint32_t events)
{
    (void)events;
    if (gpio == BOARD_PIN_MCP_INT) {
        s_irq_flag = true;
    }
}

mcp2515_status_t can_manager_init(void)
{
    s_irq_flag = false;
    s_bus_off = false;
    s_stats = (can_manager_stats_t){0};

#if BOARD_MCP2515_OSC_16MHZ
    mcp2515_osc_t osc = MCP2515_OSC_16MHZ;
#else
    mcp2515_osc_t osc = MCP2515_OSC_8MHZ;
#endif

    mcp2515_bitrate_t rate;
    switch (BOARD_CAN_BITRATE_BPS) {
        case 125000:  rate = MCP2515_BITRATE_125KBPS;  break;
        case 250000:  rate = MCP2515_BITRATE_250KBPS;  break;
        case 1000000: rate = MCP2515_BITRATE_1000KBPS; break;
        default:      rate = MCP2515_BITRATE_500KBPS;  break;
    }

    mcp2515_status_t rc = mcp2515_init(rate, osc);
    if (rc != MCP2515_OK) {
        return rc;
    }

    /* MCP2515 INT is open-drain, active low -> pull-up + falling-edge IRQ. */
    gpio_init(BOARD_PIN_MCP_INT);
    gpio_set_dir(BOARD_PIN_MCP_INT, GPIO_IN);
    gpio_pull_up(BOARD_PIN_MCP_INT);
    gpio_set_irq_enabled_with_callback(BOARD_PIN_MCP_INT, GPIO_IRQ_EDGE_FALL,
                                        true, &mcp2515_irq_handler);

    return mcp2515_set_mode(MCP2515_MODE_NORMAL);
}

void can_manager_set_rx_callback(can_rx_callback_t cb)
{
    s_rx_cb = cb;
}

bool can_manager_irq_pending(void)
{
    return s_irq_flag;
}

bool can_manager_is_bus_off(void)
{
    return s_bus_off;
}

static void drain_rx_buffer(mcp2515_rxbuf_t rxbuf)
{
    can_frame_t frame;
    while (mcp2515_receive(rxbuf, &frame) == MCP2515_OK) {
        s_stats.frames_received++;
        if (s_rx_cb) {
            s_rx_cb(&frame);
        }
    }
}

void can_manager_poll(void)
{
    /* Clear the flag up front - any INT that fires while we're draining
     * will simply set it again and be handled on the next poll. */
    s_irq_flag = false;

    drain_rx_buffer(MCP2515_RXB0);
    drain_rx_buffer(MCP2515_RXB1);

    mcp2515_error_state_t err;
    mcp2515_get_error_state(&err);

    if (err.rx0_overflow || err.rx1_overflow) {
        s_stats.rx_overflows++;
        /* Clear overflow flags in EFLG (write 0 clears per datasheet). */
        mcp2515_write_register(0x2D /* EFLG */, 0x00);
    }

    bool was_bus_off = s_bus_off;
    s_bus_off = err.bus_off;
    if (s_bus_off && !was_bus_off) {
        s_stats.bus_off_events++;
    }

    /* Any pending error interrupt flag has been observed via EFLG above;
     * clear ERRIF so it doesn't keep re-triggering the GPIO IRQ. */
    uint8_t intf = mcp2515_get_interrupt_flags();
    if (intf & MCP2515_INT_ERRIF) {
        mcp2515_clear_interrupt_flags(MCP2515_INT_ERRIF);
    }
}

mcp2515_status_t can_manager_send(const can_frame_t *frame)
{
    mcp2515_status_t rc = mcp2515_send_any(frame);
    if (rc == MCP2515_OK) {
        s_stats.frames_sent++;
    } else {
        s_stats.tx_failures++;
    }
    return rc;
}

void can_manager_get_stats(can_manager_stats_t *out)
{
    if (out) {
        *out = s_stats;
    }
}

mcp2515_status_t can_manager_recover(void)
{
#if BOARD_MCP2515_OSC_16MHZ
    mcp2515_osc_t osc = MCP2515_OSC_16MHZ;
#else
    mcp2515_osc_t osc = MCP2515_OSC_8MHZ;
#endif
    mcp2515_bitrate_t rate;
    switch (BOARD_CAN_BITRATE_BPS) {
        case 125000:  rate = MCP2515_BITRATE_125KBPS;  break;
        case 250000:  rate = MCP2515_BITRATE_250KBPS;  break;
        case 1000000: rate = MCP2515_BITRATE_1000KBPS; break;
        default:      rate = MCP2515_BITRATE_500KBPS;  break;
    }

    mcp2515_status_t rc = mcp2515_recover_bus_off(rate, osc);
    if (rc == MCP2515_OK) {
        s_bus_off = false;
        s_stats.bus_off_recoveries++;
    }
    return rc;
}
