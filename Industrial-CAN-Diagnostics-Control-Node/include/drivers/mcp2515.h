/**
 * @file mcp2515.h
 * @brief Driver for the Microchip MCP2515 stand-alone SPI CAN controller.
 *
 * Implements register-level access (per the MCP2515 datasheet SPI command
 * set), bit-timing configuration, mode control, hardware acceptance
 * filters/masks, TX/RX buffer access and error/status reporting.
 *
 * This driver talks to the physical bus through a TJA1050 (or compatible)
 * high-speed CAN transceiver wired to the MCP2515 TXCAN/RXCAN pins.
 */
#ifndef DRV_MCP2515_H
#define DRV_MCP2515_H

#include <stdint.h>
#include <stdbool.h>
#include "can/can_frame.h"

/* ---- MCP2515 operating modes (CANCTRL / CANSTAT REQOP bits) ---- */
typedef enum {
    MCP2515_MODE_NORMAL      = 0x00,
    MCP2515_MODE_SLEEP       = 0x01,
    MCP2515_MODE_LOOPBACK    = 0x02,
    MCP2515_MODE_LISTEN_ONLY = 0x03,
    MCP2515_MODE_CONFIG      = 0x04,
} mcp2515_mode_t;

/* ---- Supported bit-rate presets ---- */
typedef enum {
    MCP2515_BITRATE_125KBPS,
    MCP2515_BITRATE_250KBPS,
    MCP2515_BITRATE_500KBPS,
    MCP2515_BITRATE_1000KBPS,
} mcp2515_bitrate_t;

/** Crystal frequency of the MCP2515 breakout board being used. */
typedef enum {
    MCP2515_OSC_8MHZ,
    MCP2515_OSC_16MHZ,
} mcp2515_osc_t;

/* ---- CANINTF interrupt flag bits (also used as our own event mask) ---- */
#define MCP2515_INT_RX0IF   0x01
#define MCP2515_INT_RX1IF   0x02
#define MCP2515_INT_TX0IF   0x04
#define MCP2515_INT_TX1IF   0x08
#define MCP2515_INT_TX2IF   0x10
#define MCP2515_INT_ERRIF   0x20
#define MCP2515_INT_WAKIF   0x40
#define MCP2515_INT_MERRF   0x80

/* ---- EFLG error-flag register bits ---- */
#define MCP2515_EFLG_EWARN   0x01
#define MCP2515_EFLG_RXWAR   0x02
#define MCP2515_EFLG_TXWAR   0x04
#define MCP2515_EFLG_RXEP    0x08
#define MCP2515_EFLG_TXEP    0x10
#define MCP2515_EFLG_TXBO    0x20  /* bus-off */
#define MCP2515_EFLG_RX0OVR  0x40
#define MCP2515_EFLG_RX1OVR  0x80

typedef enum {
    MCP2515_TXB0 = 0,
    MCP2515_TXB1 = 1,
    MCP2515_TXB2 = 2,
} mcp2515_txbuf_t;

typedef enum {
    MCP2515_RXB0 = 0,
    MCP2515_RXB1 = 1,
} mcp2515_rxbuf_t;

typedef enum {
    MCP2515_OK = 0,
    MCP2515_ERR_INIT_FAIL   = -1,
    MCP2515_ERR_TX_TIMEOUT  = -2,
    MCP2515_ERR_TX_BUSY     = -3,
    MCP2515_ERR_NO_MESSAGE  = -4,
    MCP2515_ERR_INVALID_ARG = -5,
} mcp2515_status_t;

/** Snapshot of the controller's live error state (from EFLG/TEC/REC). */
typedef struct {
    uint8_t tec;          /**< transmit error counter */
    uint8_t rec;          /**< receive error counter  */
    bool    error_warning;
    bool    error_passive;
    bool    bus_off;
    bool    rx0_overflow;
    bool    rx1_overflow;
} mcp2515_error_state_t;

/* ---------------------------------------------------------------------- */
/* Lifecycle                                                              */
/* ---------------------------------------------------------------------- */

/**
 * Full bring-up: resets the chip, programs bit timing for the requested
 * bitrate/oscillator, clears filters/masks to "accept all", enables RX
 * interrupts and leaves the controller in MCP2515_MODE_CONFIG.
 * Caller must subsequently call mcp2515_set_mode(MCP2515_MODE_NORMAL).
 */
mcp2515_status_t mcp2515_init(mcp2515_bitrate_t bitrate, mcp2515_osc_t osc);

/** Issue the SPI RESET instruction (equivalent to hard reset). */
void mcp2515_reset(void);

/** Reprogram CNF1/CNF2/CNF3 for the given bitrate/oscillator pair. */
mcp2515_status_t mcp2515_set_bitrate(mcp2515_bitrate_t bitrate, mcp2515_osc_t osc);

/** Request an operating mode and block (bounded) until CANSTAT confirms it. */
mcp2515_status_t mcp2515_set_mode(mcp2515_mode_t mode);

/* ---------------------------------------------------------------------- */
/* Register-level primitives (exposed for diagnostics/tests)              */
/* ---------------------------------------------------------------------- */

void    mcp2515_write_register(uint8_t addr, uint8_t value);
uint8_t mcp2515_read_register(uint8_t addr);
void    mcp2515_read_registers(uint8_t addr, uint8_t *buf, uint8_t len);
void    mcp2515_bit_modify(uint8_t addr, uint8_t mask, uint8_t value);
uint8_t mcp2515_read_status(void);     /* SPI READ STATUS instruction   */
uint8_t mcp2515_rx_status(void);       /* SPI RX STATUS instruction     */

/* ---------------------------------------------------------------------- */
/* Filters / masks                                                        */
/* ---------------------------------------------------------------------- */

/**
 * Program one of the two acceptance masks (RXM0/RXM1). Must be called
 * while the controller is in configuration mode.
 */
mcp2515_status_t mcp2515_set_mask(uint8_t mask_index, uint32_t mask, bool extended);

/**
 * Program one of the six acceptance filters (RXF0..RXF5). filter_index
 * 0-1 feed RXB0, 2-5 feed RXB1. Must be called in configuration mode.
 */
mcp2515_status_t mcp2515_set_filter(uint8_t filter_index, uint32_t filter, bool extended);

/* ---------------------------------------------------------------------- */
/* TX / RX                                                                */
/* ---------------------------------------------------------------------- */

/** Load and request transmission of a frame on the given TX buffer. */
mcp2515_status_t mcp2515_send(mcp2515_txbuf_t txbuf, const can_frame_t *frame);

/**
 * Send on whichever TX buffer is currently free.
 * @return MCP2515_OK, or MCP2515_ERR_TX_BUSY if all three are pending.
 */
mcp2515_status_t mcp2515_send_any(const can_frame_t *frame);

/** Non-blocking receive: returns MCP2515_ERR_NO_MESSAGE if buffer empty. */
mcp2515_status_t mcp2515_receive(mcp2515_rxbuf_t rxbuf, can_frame_t *frame);

/** True if either RX buffer currently holds a message (from READ STATUS). */
bool mcp2515_rx_pending(void);

/* ---------------------------------------------------------------------- */
/* Interrupts / status / errors                                          */
/* ---------------------------------------------------------------------- */

uint8_t mcp2515_get_interrupt_flags(void);          /* CANINTF            */
void    mcp2515_clear_interrupt_flags(uint8_t mask);
void    mcp2515_enable_interrupts(uint8_t mask);     /* CANINTE |=         */

/** Read TEC/REC/EFLG and decode into a structured snapshot. */
void mcp2515_get_error_state(mcp2515_error_state_t *out);

/** Request a bus-off recovery attempt (re-init + return to normal mode). */
mcp2515_status_t mcp2515_recover_bus_off(mcp2515_bitrate_t bitrate, mcp2515_osc_t osc);

#endif /* DRV_MCP2515_H */
