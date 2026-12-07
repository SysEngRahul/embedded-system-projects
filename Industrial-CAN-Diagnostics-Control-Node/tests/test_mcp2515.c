/**
 * @file test_mcp2515.c
 * @brief Host-side tests for drivers/mcp2515.c, linked against
 *        mocks/spi_mock.c instead of the real Pico SDK SPI driver.
 *        Verifies register-level ID/DLC encoding for TX and decoding
 *        for RX, and the config->normal mode transition.
 */
#include "drivers/mcp2515.h"
#include <stdio.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_failures++;                                                   \
        }                                                                   \
    } while (0)

/* Register addresses duplicated here (mirrors drivers/mcp2515.c's private
 * map) purely so the test can peek at raw bytes the driver wrote, via the
 * driver's own public mcp2515_read_register() - i.e. still going through
 * the same "SPI" path the real hardware would see. */
#define REG_TXB0CTRL 0x30
#define REG_CANINTF  0x2C
#define REG_RXB0CTRL 0x60

static void test_init_and_mode_transition(void)
{
    mcp2515_status_t rc = mcp2515_init(MCP2515_BITRATE_500KBPS, MCP2515_OSC_8MHZ);
    CHECK(rc == MCP2515_OK);

    rc = mcp2515_set_mode(MCP2515_MODE_NORMAL);
    CHECK(rc == MCP2515_OK);
}

static void test_tx_standard_id_encoding(void)
{
    mcp2515_init(MCP2515_BITRATE_500KBPS, MCP2515_OSC_8MHZ);

    can_frame_t frame;
    can_frame_init(&frame, 0x123, false); /* 11-bit standard ID */
    frame.dlc = 4;
    frame.data[0] = 0xDE;
    frame.data[1] = 0xAD;
    frame.data[2] = 0xBE;
    frame.data[3] = 0xEF;

    mcp2515_status_t rc = mcp2515_send(MCP2515_TXB0, &frame);
    CHECK(rc == MCP2515_OK);

    /* TXB0SIDH = TXB0CTRL + 1, TXB0SIDL = +2, ... DLC = +5, data = +6.. */
    uint8_t sidh = mcp2515_read_register(REG_TXB0CTRL + 1);
    uint8_t sidl = mcp2515_read_register(REG_TXB0CTRL + 2);
    uint8_t dlc  = mcp2515_read_register(REG_TXB0CTRL + 5);
    uint8_t d0   = mcp2515_read_register(REG_TXB0CTRL + 6);
    uint8_t d3   = mcp2515_read_register(REG_TXB0CTRL + 9);

    /* 0x123 = 0b100_1000_0011 -> SIDH = id>>3 = 0x24, SIDL = (id&7)<<5 = 0x60 */
    CHECK(sidh == 0x24);
    CHECK(sidl == 0x60);
    CHECK(dlc == 4);
    CHECK(d0 == 0xDE);
    CHECK(d3 == 0xEF);
}

static void test_tx_busy_detection(void)
{
    mcp2515_init(MCP2515_BITRATE_500KBPS, MCP2515_OSC_8MHZ);

    /* Simulate "previous frame still pending" by setting TXREQ (bit 3)
     * directly on TXB0CTRL, the same way the real chip would leave it
     * set until arbitration completes. */
    mcp2515_write_register(REG_TXB0CTRL, 0x08);

    can_frame_t frame;
    can_frame_init(&frame, 0x001, false);
    frame.dlc = 0;

    mcp2515_status_t rc = mcp2515_send(MCP2515_TXB0, &frame);
    CHECK(rc == MCP2515_ERR_TX_BUSY);
}

static void test_rx_standard_id_decoding(void)
{
    mcp2515_init(MCP2515_BITRATE_500KBPS, MCP2515_OSC_8MHZ);

    /* Manually poke RXB0 registers to look like a received frame with
     * ID 0x123, DLC 2, data {0x11, 0x22} - then flag RX0IF so the
     * driver believes a message has arrived, exactly as the real
     * MCP2515 would present it after an RX interrupt. */
    mcp2515_write_register(REG_RXB0CTRL + 1, 0x24); /* SIDH */
    mcp2515_write_register(REG_RXB0CTRL + 2, 0x60); /* SIDL, standard (EXIDE=0) */
    mcp2515_write_register(REG_RXB0CTRL + 3, 0x00); /* EID8 */
    mcp2515_write_register(REG_RXB0CTRL + 4, 0x00); /* EID0 */
    mcp2515_write_register(REG_RXB0CTRL + 5, 0x02); /* DLC = 2 */
    mcp2515_write_register(REG_RXB0CTRL + 6, 0x11);
    mcp2515_write_register(REG_RXB0CTRL + 7, 0x22);
    mcp2515_write_register(REG_CANINTF, MCP2515_INT_RX0IF);

    can_frame_t frame;
    mcp2515_status_t rc = mcp2515_receive(MCP2515_RXB0, &frame);
    CHECK(rc == MCP2515_OK);
    CHECK(frame.id == 0x123);
    CHECK(frame.extended == false);
    CHECK(frame.dlc == 2);
    CHECK(frame.data[0] == 0x11);
    CHECK(frame.data[1] == 0x22);

    /* Flag should now be cleared - a second receive call must report
     * "no message" rather than replaying the same frame. */
    can_frame_t frame2;
    rc = mcp2515_receive(MCP2515_RXB0, &frame2);
    CHECK(rc == MCP2515_ERR_NO_MESSAGE);
}

int main(void)
{
    test_init_and_mode_transition();
    test_tx_standard_id_encoding();
    test_tx_busy_detection();
    test_rx_standard_id_decoding();

    if (g_failures == 0) {
        printf("test_mcp2515: all tests passed\n");
        return 0;
    }
    fprintf(stderr, "test_mcp2515: %d failure(s)\n", g_failures);
    return 1;
}
