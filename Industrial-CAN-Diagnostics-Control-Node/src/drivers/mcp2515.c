/**
 * @file mcp2515.c
 * @brief MCP2515 register-level driver implementation.
 *
 * SPI instruction set and register map per the Microchip MCP2515 datasheet.
 */
#include "drivers/mcp2515.h"
#include "drivers/spi.h"

#include <string.h>

#if defined(PICO_SDK_VERSION_MAJOR)
#include "pico/time.h"
#define MCP_SLEEP_US(us) sleep_us(us)
#define MCP_TIME_MS()    to_ms_since_boot(get_absolute_time())
#else
/* Host / unit-test build: no real timing available. */
#define MCP_SLEEP_US(us) ((void)0)
#define MCP_TIME_MS()    (0u)
#endif

/* ------------------------------------------------------------------- */
/* SPI instruction set (MCP2515 datasheet, section 12.0)               */
/* ------------------------------------------------------------------- */
#define CMD_RESET        0xC0
#define CMD_READ         0x03
#define CMD_READ_RX      0x90  /* + (n<<2|m<<1), fast-read of RX buffers */
#define CMD_WRITE        0x02
#define CMD_WRITE_TX     0x40  /* + address offset, fast-load TX buffers */
#define CMD_RTS          0x80  /* + txbuf bitmask (TXB0=1,TXB1=2,TXB2=4) */
#define CMD_READ_STATUS  0xA0
#define CMD_RX_STATUS    0xB0
#define CMD_BIT_MODIFY   0x05

/* ------------------------------------------------------------------- */
/* Register addresses (MCP2515 datasheet, register summary)            */
/* ------------------------------------------------------------------- */
#define REG_BFPCTRL   0x0C
#define REG_TXRTSCTRL 0x0D
#define REG_CANSTAT   0x0E
#define REG_CANCTRL   0x0F
#define REG_TEC       0x1C
#define REG_REC       0x1D
#define REG_CNF3      0x28
#define REG_CNF2      0x29
#define REG_CNF1      0x2A
#define REG_CANINTE   0x2B
#define REG_CANINTF   0x2C
#define REG_EFLG      0x2D

#define REG_RXM0SIDH  0x20
#define REG_RXM1SIDH  0x24
#define REG_RXF0SIDH  0x00
#define REG_RXF1SIDH  0x04
#define REG_RXF2SIDH  0x08
#define REG_RXF3SIDH  0x10
#define REG_RXF4SIDH  0x14
#define REG_RXF5SIDH  0x18

#define REG_TXB0CTRL  0x30
#define REG_TXB1CTRL  0x40
#define REG_TXB2CTRL  0x50
#define TXB_SIDH_OFFSET 1  /* SIDH is CTRL_addr + 1 */

#define REG_RXB0CTRL  0x60
#define REG_RXB1CTRL  0x70
#define RXB_SIDH_OFFSET 1

#define CANCTRL_REQOP_SHIFT 5
#define CANSTAT_OPMOD_SHIFT 5
#define CANSTAT_OPMOD_MASK  0xE0

/* RXBnCTRL RXM bits: 11 = accept-all (masks/filters disabled) */
#define RXB_RXM_ANY   0x60

/* ------------------------------------------------------------------- */
/* Bit-timing tables                                                    */
/*                                                                      */
/* Values below are the widely-validated CNF1/CNF2/CNF3 combinations    */
/* used across the MCP2515 driver ecosystem (Microchip AN, Seeed/       */
/* autowp/arduino-mcp2515 libraries) for standard bitrates, sampled at  */
/* ~87.5% and within the CAN spec's recommended propagation/phase seg   */
/* budget. Re-derive with a bit-timing calculator if a non-standard     */
/* crystal is used.                                                     */
/* ------------------------------------------------------------------- */
typedef struct {
    uint8_t cnf1, cnf2, cnf3;
} bit_timing_t;

static const bit_timing_t k_timing_8mhz[4] = {
    [MCP2515_BITRATE_125KBPS]  = { 0x01, 0xB1, 0x85 },
    [MCP2515_BITRATE_250KBPS]  = { 0x00, 0xB1, 0x85 },
    [MCP2515_BITRATE_500KBPS]  = { 0x00, 0x90, 0x82 },
    [MCP2515_BITRATE_1000KBPS] = { 0x00, 0x80, 0x00 },
};

static const bit_timing_t k_timing_16mhz[4] = {
    [MCP2515_BITRATE_125KBPS]  = { 0x03, 0xF0, 0x86 },
    [MCP2515_BITRATE_250KBPS]  = { 0x41, 0xF1, 0x85 },
    [MCP2515_BITRATE_500KBPS]  = { 0x00, 0xF0, 0x86 },
    [MCP2515_BITRATE_1000KBPS] = { 0x00, 0xD0, 0x82 },
};

/* ------------------------------------------------------------------- */
/* SPI primitives                                                       */
/* ------------------------------------------------------------------- */

void mcp2515_write_register(uint8_t addr, uint8_t value)
{
    uint8_t tx[3] = { CMD_WRITE, addr, value };
    spi_drv_cs_select();
    spi_drv_write(tx, sizeof(tx));
    spi_drv_cs_deselect();
}

uint8_t mcp2515_read_register(uint8_t addr)
{
    uint8_t out;
    mcp2515_read_registers(addr, &out, 1);
    return out;
}

void mcp2515_read_registers(uint8_t addr, uint8_t *buf, uint8_t len)
{
    spi_drv_cs_select();
    uint8_t hdr[2] = { CMD_READ, addr };
    spi_drv_write(hdr, sizeof(hdr));
    for (uint8_t i = 0; i < len; i++) {
        buf[i] = spi_drv_write_read_byte(0x00);
    }
    spi_drv_cs_deselect();
}

void mcp2515_bit_modify(uint8_t addr, uint8_t mask, uint8_t value)
{
    uint8_t tx[4] = { CMD_BIT_MODIFY, addr, mask, value };
    spi_drv_cs_select();
    spi_drv_write(tx, sizeof(tx));
    spi_drv_cs_deselect();
}

uint8_t mcp2515_read_status(void)
{
    spi_drv_cs_select();
    spi_drv_write_read_byte(CMD_READ_STATUS);
    uint8_t status = spi_drv_write_read_byte(0x00);
    spi_drv_cs_deselect();
    return status;
}

uint8_t mcp2515_rx_status(void)
{
    spi_drv_cs_select();
    spi_drv_write_read_byte(CMD_RX_STATUS);
    uint8_t status = spi_drv_write_read_byte(0x00);
    spi_drv_cs_deselect();
    return status;
}

void mcp2515_reset(void)
{
    spi_drv_cs_select();
    spi_drv_write_read_byte(CMD_RESET);
    spi_drv_cs_deselect();
    MCP_SLEEP_US(2000); /* datasheet: allow oscillator start-up time */
}

/* ------------------------------------------------------------------- */
/* Mode control                                                         */
/* ------------------------------------------------------------------- */

mcp2515_status_t mcp2515_set_mode(mcp2515_mode_t mode)
{
    mcp2515_bit_modify(REG_CANCTRL, 0xE0, (uint8_t)(mode << CANCTRL_REQOP_SHIFT));

    uint32_t start = MCP_TIME_MS();
    for (;;) {
        uint8_t stat = mcp2515_read_register(REG_CANSTAT);
        uint8_t opmod = (uint8_t)((stat & CANSTAT_OPMOD_MASK) >> CANSTAT_OPMOD_SHIFT);
        if (opmod == (uint8_t)mode) {
            return MCP2515_OK;
        }
        if ((MCP_TIME_MS() - start) > 50) {
            return MCP2515_ERR_INIT_FAIL;
        }
        MCP_SLEEP_US(100);
    }
}

mcp2515_status_t mcp2515_set_bitrate(mcp2515_bitrate_t bitrate, mcp2515_osc_t osc)
{
    if (bitrate > MCP2515_BITRATE_1000KBPS) {
        return MCP2515_ERR_INVALID_ARG;
    }
    const bit_timing_t *t = (osc == MCP2515_OSC_8MHZ)
                                 ? &k_timing_8mhz[bitrate]
                                 : &k_timing_16mhz[bitrate];

    /* Bit timing registers may only be written in configuration mode. */
    mcp2515_write_register(REG_CNF1, t->cnf1);
    mcp2515_write_register(REG_CNF2, t->cnf2);
    mcp2515_write_register(REG_CNF3, t->cnf3);
    return MCP2515_OK;
}

/* ------------------------------------------------------------------- */
/* Lifecycle                                                             */
/* ------------------------------------------------------------------- */

mcp2515_status_t mcp2515_init(mcp2515_bitrate_t bitrate, mcp2515_osc_t osc)
{
    spi_drv_init();
    mcp2515_reset(); /* chip boots directly into configuration mode */

    /* Confirm we are actually in config mode before touching CNF regs. */
    uint8_t stat = mcp2515_read_register(REG_CANSTAT);
    if (((stat & CANSTAT_OPMOD_MASK) >> CANSTAT_OPMOD_SHIFT) != MCP2515_MODE_CONFIG) {
        return MCP2515_ERR_INIT_FAIL;
    }

    mcp2515_status_t rc = mcp2515_set_bitrate(bitrate, osc);
    if (rc != MCP2515_OK) {
        return rc;
    }

    /* Default: accept-all on both RX buffers, RX1 also receives BUKT
     * roll-over from RX0 so a burst of frames does not stall reception. */
    mcp2515_write_register(REG_RXB0CTRL, RXB_RXM_ANY | 0x04 /* BUKT */);
    mcp2515_write_register(REG_RXB1CTRL, RXB_RXM_ANY);

    /* Clear masks/filters to 0 (irrelevant while RXM=11, but keeps state
     * deterministic in case the application later tightens filtering). */
    for (uint8_t i = 0; i < 4; i++) {
        mcp2515_write_register(REG_RXM0SIDH + i, 0x00);
        mcp2515_write_register(REG_RXM1SIDH + i, 0x00);
    }

    /* Enable RX + error interrupts; leave TX interrupts off (we poll TX
     * completion via the status/CTRL registers, which is simpler and
     * keeps the ISR budget small). */
    mcp2515_write_register(REG_CANINTE,
                            MCP2515_INT_RX0IF | MCP2515_INT_RX1IF | MCP2515_INT_ERRIF);
    mcp2515_write_register(REG_CANINTF, 0x00);
    mcp2515_write_register(REG_EFLG, 0x00);

    return MCP2515_OK;
}

/* ------------------------------------------------------------------- */
/* Filters / masks                                                      */
/* ------------------------------------------------------------------- */

/** Encode an 11-bit standard ID into SIDH/SIDL the way the MCP2515 wants. */
static void encode_std_id(uint32_t id, uint8_t *sidh, uint8_t *sidl)
{
    *sidh = (uint8_t)((id >> 3) & 0xFF);
    *sidl = (uint8_t)((id & 0x07) << 5);
}

mcp2515_status_t mcp2515_set_mask(uint8_t mask_index, uint32_t mask, bool extended)
{
    if (mask_index > 1) {
        return MCP2515_ERR_INVALID_ARG;
    }
    uint8_t base = (mask_index == 0) ? REG_RXM0SIDH : REG_RXM1SIDH;
    uint8_t sidh, sidl;

    if (extended) {
        /* Full 29-bit mask spread across SIDH/SIDL/EID8/EID0. */
        sidh = (uint8_t)((mask >> 21) & 0xFF);
        sidl = (uint8_t)(((mask >> 18) & 0x07) << 5) | 0x08 |
               (uint8_t)((mask >> 16) & 0x03);
        mcp2515_write_register(base + 0, sidh);
        mcp2515_write_register(base + 1, sidl);
        mcp2515_write_register(base + 2, (uint8_t)((mask >> 8) & 0xFF));
        mcp2515_write_register(base + 3, (uint8_t)(mask & 0xFF));
    } else {
        encode_std_id(mask, &sidh, &sidl);
        mcp2515_write_register(base + 0, sidh);
        mcp2515_write_register(base + 1, sidl);
        mcp2515_write_register(base + 2, 0x00);
        mcp2515_write_register(base + 3, 0x00);
    }
    return MCP2515_OK;
}

mcp2515_status_t mcp2515_set_filter(uint8_t filter_index, uint32_t filter, bool extended)
{
    static const uint8_t k_filter_base[6] = {
        REG_RXF0SIDH, REG_RXF1SIDH, REG_RXF2SIDH,
        REG_RXF3SIDH, REG_RXF4SIDH, REG_RXF5SIDH,
    };
    if (filter_index > 5) {
        return MCP2515_ERR_INVALID_ARG;
    }
    uint8_t base = k_filter_base[filter_index];
    uint8_t sidh, sidl;

    if (extended) {
        sidh = (uint8_t)((filter >> 21) & 0xFF);
        sidl = (uint8_t)(((filter >> 18) & 0x07) << 5) | 0x08 |
               (uint8_t)((filter >> 16) & 0x03);
        mcp2515_write_register(base + 0, sidh);
        mcp2515_write_register(base + 1, sidl);
        mcp2515_write_register(base + 2, (uint8_t)((filter >> 8) & 0xFF));
        mcp2515_write_register(base + 3, (uint8_t)(filter & 0xFF));
    } else {
        encode_std_id(filter, &sidh, &sidl);
        mcp2515_write_register(base + 0, sidh);
        mcp2515_write_register(base + 1, sidl);
        mcp2515_write_register(base + 2, 0x00);
        mcp2515_write_register(base + 3, 0x00);
    }

    /* Filters only take effect once RXBnCTRL.RXM selects "use masks and
     * filters" (00). The application can tighten this after init() via
     * mcp2515_write_register on RXB0CTRL/RXB1CTRL if desired; default
     * stays accept-all for simplicity of bring-up and bench testing. */
    return MCP2515_OK;
}

/* ------------------------------------------------------------------- */
/* TX                                                                    */
/* ------------------------------------------------------------------- */

static uint8_t txbuf_ctrl_addr(mcp2515_txbuf_t b)
{
    switch (b) {
        case MCP2515_TXB0: return REG_TXB0CTRL;
        case MCP2515_TXB1: return REG_TXB1CTRL;
        case MCP2515_TXB2: return REG_TXB2CTRL;
        default:           return REG_TXB0CTRL;
    }
}

static uint8_t txbuf_rts_bit(mcp2515_txbuf_t b)
{
    return (uint8_t)(1u << b); /* RTS instruction low 3 bits = TXB0,TXB1,TXB2 */
}

mcp2515_status_t mcp2515_send(mcp2515_txbuf_t txbuf, const can_frame_t *frame)
{
    if (frame == NULL || frame->dlc > CAN_MAX_DLC) {
        return MCP2515_ERR_INVALID_ARG;
    }

    uint8_t ctrl_addr = txbuf_ctrl_addr(txbuf);

    /* TXREQ (bit 3) high means a previous frame is still pending. */
    uint8_t ctrl = mcp2515_read_register(ctrl_addr);
    if (ctrl & 0x08) {
        return MCP2515_ERR_TX_BUSY;
    }

    uint8_t sidh, sidl, eid8 = 0, eid0 = 0;
    if (frame->extended) {
        sidh = (uint8_t)((frame->id >> 21) & 0xFF);
        sidl = (uint8_t)(((frame->id >> 18) & 0x07) << 5) | 0x08 |
               (uint8_t)((frame->id >> 16) & 0x03);
        eid8 = (uint8_t)((frame->id >> 8) & 0xFF);
        eid0 = (uint8_t)(frame->id & 0xFF);
    } else {
        encode_std_id(frame->id, &sidh, &sidl);
    }

    uint8_t dlc_byte = (uint8_t)(frame->dlc & 0x0F);
    if (frame->rtr) {
        dlc_byte |= 0x40;
    }

    uint8_t sidh_addr = ctrl_addr + TXB_SIDH_OFFSET;
    mcp2515_write_register(sidh_addr + 0, sidh);
    mcp2515_write_register(sidh_addr + 1, sidl);
    mcp2515_write_register(sidh_addr + 2, eid8);
    mcp2515_write_register(sidh_addr + 3, eid0);
    mcp2515_write_register(sidh_addr + 4, dlc_byte);
    for (uint8_t i = 0; i < frame->dlc; i++) {
        mcp2515_write_register(sidh_addr + 5 + i, frame->data[i]);
    }

    /* Request-to-send. */
    spi_drv_cs_select();
    spi_drv_write_read_byte((uint8_t)(CMD_RTS | txbuf_rts_bit(txbuf)));
    spi_drv_cs_deselect();

    return MCP2515_OK;
}

mcp2515_status_t mcp2515_send_any(const can_frame_t *frame)
{
    static const mcp2515_txbuf_t order[3] = { MCP2515_TXB0, MCP2515_TXB1, MCP2515_TXB2 };
    for (int i = 0; i < 3; i++) {
        mcp2515_status_t rc = mcp2515_send(order[i], frame);
        if (rc == MCP2515_OK) {
            return MCP2515_OK;
        }
    }
    return MCP2515_ERR_TX_BUSY;
}

/* ------------------------------------------------------------------- */
/* RX                                                                    */
/* ------------------------------------------------------------------- */

bool mcp2515_rx_pending(void)
{
    uint8_t stat = mcp2515_read_status();
    /* READ STATUS bit0 = RX0IF, bit1 = RX1IF (datasheet fig 12-8). */
    return (stat & 0x03) != 0;
}

mcp2515_status_t mcp2515_receive(mcp2515_rxbuf_t rxbuf, can_frame_t *frame)
{
    if (frame == NULL) {
        return MCP2515_ERR_INVALID_ARG;
    }

    uint8_t int_flag = (rxbuf == MCP2515_RXB0) ? MCP2515_INT_RX0IF : MCP2515_INT_RX1IF;
    uint8_t intf = mcp2515_read_register(REG_CANINTF);
    if (!(intf & int_flag)) {
        return MCP2515_ERR_NO_MESSAGE;
    }

    uint8_t ctrl_addr = (rxbuf == MCP2515_RXB0) ? REG_RXB0CTRL : REG_RXB1CTRL;
    uint8_t sidh_addr = ctrl_addr + RXB_SIDH_OFFSET;

    uint8_t raw[5];
    mcp2515_read_registers(sidh_addr, raw, sizeof(raw));

    uint8_t sidh = raw[0], sidl = raw[1], eid8 = raw[2], eid0 = raw[3], dlc_byte = raw[4];

    bool extended = (sidl & 0x08) != 0;
    if (extended) {
        frame->id = ((uint32_t)sidh << 21) |
                    (((uint32_t)(sidl >> 5) & 0x07) << 18) |
                    (((uint32_t)(sidl & 0x03)) << 16) |
                    ((uint32_t)eid8 << 8) |
                    (uint32_t)eid0;
        frame->extended = true;
    } else {
        frame->id = ((uint32_t)sidh << 3) | ((uint32_t)(sidl >> 5) & 0x07);
        frame->extended = false;
    }

    frame->rtr = (dlc_byte & 0x40) != 0;
    frame->dlc = dlc_byte & 0x0F;
    if (frame->dlc > CAN_MAX_DLC) {
        frame->dlc = CAN_MAX_DLC;
    }

    if (!frame->rtr) {
        mcp2515_read_registers((uint8_t)(sidh_addr + 5), frame->data, frame->dlc);
    } else {
        memset(frame->data, 0, sizeof(frame->data));
    }

    mcp2515_clear_interrupt_flags(int_flag);
    return MCP2515_OK;
}

/* ------------------------------------------------------------------- */
/* Interrupts / errors                                                  */
/* ------------------------------------------------------------------- */

uint8_t mcp2515_get_interrupt_flags(void)
{
    return mcp2515_read_register(REG_CANINTF);
}

void mcp2515_clear_interrupt_flags(uint8_t mask)
{
    mcp2515_bit_modify(REG_CANINTF, mask, 0x00);
}

void mcp2515_enable_interrupts(uint8_t mask)
{
    mcp2515_bit_modify(REG_CANINTE, mask, mask);
}

void mcp2515_get_error_state(mcp2515_error_state_t *out)
{
    if (!out) {
        return;
    }
    out->tec = mcp2515_read_register(REG_TEC);
    out->rec = mcp2515_read_register(REG_REC);
    uint8_t eflg = mcp2515_read_register(REG_EFLG);
    out->error_warning = (eflg & MCP2515_EFLG_EWARN) != 0;
    out->error_passive = (eflg & (MCP2515_EFLG_TXEP | MCP2515_EFLG_RXEP)) != 0;
    out->bus_off       = (eflg & MCP2515_EFLG_TXBO) != 0;
    out->rx0_overflow   = (eflg & MCP2515_EFLG_RX0OVR) != 0;
    out->rx1_overflow   = (eflg & MCP2515_EFLG_RX1OVR) != 0;
}

mcp2515_status_t mcp2515_recover_bus_off(mcp2515_bitrate_t bitrate, mcp2515_osc_t osc)
{
    /* Per datasheet: leaving bus-off requires 128 occurrences of 11
     * consecutive recessive bits, which happens automatically once the
     * controller re-enters an active mode on an idle-but-healthy bus.
     * We reset the controller state and error flags, then request
     * normal mode again; if the underlying fault is gone the hardware
     * error counters will fall away on their own. */
    mcp2515_status_t rc = mcp2515_init(bitrate, osc);
    if (rc != MCP2515_OK) {
        return rc;
    }
    mcp2515_write_register(REG_EFLG, 0x00);
    return mcp2515_set_mode(MCP2515_MODE_NORMAL);
}
