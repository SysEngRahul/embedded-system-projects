/**
 * @file spi_mock.c
 * @brief Minimal MCP2515 SPI-protocol emulator used to unit-test
 *        drivers/mcp2515.c on the host, without any Pico SDK / real
 *        hardware. Implements just enough of the datasheet's SPI
 *        instruction set (RESET, READ, WRITE, BIT MODIFY, RTS,
 *        READ STATUS) to exercise the driver's register encoding.
 *
 * This file satisfies the same interface as src/drivers/spi.c
 * (include/drivers/spi.h) so it links in place of the real driver.
 */
#include "drivers/spi.h"
#include <string.h>

#define CMD_RESET        0xC0
#define CMD_READ         0x03
#define CMD_WRITE        0x02
#define CMD_READ_STATUS  0xA0
#define CMD_RX_STATUS    0xB0
#define CMD_BIT_MODIFY   0x05

#define REG_CANSTAT 0x0E
#define REG_CANCTRL 0x0F

static uint8_t s_regs[256];

static int      s_byte_index;
static uint8_t  s_cmd;
static uint8_t  s_addr;
static uint8_t  s_bitmod_mask;

void spi_drv_init(void)
{
    memset(s_regs, 0, sizeof(s_regs));
    s_regs[REG_CANSTAT] = 0x80; /* boot-up default: configuration mode */
}

void spi_drv_cs_select(void)
{
    s_byte_index = 0;
    s_cmd = 0xFF;
}

void spi_drv_cs_deselect(void)
{
    /* no-op for the mock */
}

static uint8_t process_byte(uint8_t tx)
{
    uint8_t rx = 0xFF;

    if (s_byte_index == 0) {
        s_cmd = tx;
        s_byte_index++;

        if (s_cmd == CMD_RESET) {
            memset(s_regs, 0, sizeof(s_regs));
            s_regs[REG_CANSTAT] = 0x80; /* -> configuration mode */
        } else if (s_cmd == CMD_READ_STATUS || s_cmd == CMD_RX_STATUS) {
            rx = 0x00; /* mock: nothing pending, no TX complete flags set */
        }
        return rx;
    }

    switch (s_cmd) {
        case CMD_WRITE:
            if (s_byte_index == 1) {
                s_addr = tx;
            } else {
                s_regs[s_addr] = tx;
                if (s_addr == REG_CANCTRL) {
                    /* Mirror REQOP -> OPMOD instantly (mock has no real
                     * mode-transition delay). */
                    s_regs[REG_CANSTAT] = (uint8_t)((s_regs[REG_CANSTAT] & 0x1F) |
                                                     (tx & 0xE0));
                }
                s_addr++;
            }
            s_byte_index++;
            break;

        case CMD_READ:
            if (s_byte_index == 1) {
                s_addr = tx;
            } else {
                rx = s_regs[s_addr];
                s_addr++;
            }
            s_byte_index++;
            break;

        case CMD_BIT_MODIFY:
            if (s_byte_index == 1) {
                s_addr = tx;
            } else if (s_byte_index == 2) {
                s_bitmod_mask = tx;
            } else {
                s_regs[s_addr] = (uint8_t)((s_regs[s_addr] & ~s_bitmod_mask) |
                                            (tx & s_bitmod_mask));
                if (s_addr == REG_CANCTRL) {
                    s_regs[REG_CANSTAT] =
                        (uint8_t)((s_regs[REG_CANSTAT] & (uint8_t)~s_bitmod_mask) |
                                  (tx & s_bitmod_mask));
                }
            }
            s_byte_index++;
            break;

        default:
            /* RTS (0x80-0x87) and anything else: no state to update for
             * these tests - transmission is modelled as instantaneous. */
            s_byte_index++;
            break;
    }
    return rx;
}

void spi_drv_transfer(const uint8_t *tx, uint8_t *rx, size_t len)
{
    for (size_t i = 0; i < len; i++) {
        uint8_t out = process_byte(tx ? tx[i] : 0x00);
        if (rx) {
            rx[i] = out;
        }
    }
}

void spi_drv_write(const uint8_t *tx, size_t len)
{
    spi_drv_transfer(tx, NULL, len);
}

uint8_t spi_drv_write_read_byte(uint8_t tx)
{
    return process_byte(tx);
}
