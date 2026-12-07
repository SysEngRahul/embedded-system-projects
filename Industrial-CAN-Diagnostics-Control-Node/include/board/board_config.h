/**
 * @file board_config.h
 * @brief Physical pin mapping and board-level constants for the
 *        Industrial CAN Diagnostics & Control Node.
 *
 * Target MCU : Raspberry Pi Pico 2 (RP2350)
 * CAN stack  : MCP2515 (SPI CAN controller) + TJA1050 (CAN transceiver)
 *
 * Wiring (SPI0):
 *   Pico 2 GP18 (SCK)  -> MCP2515 SCK
 *   Pico 2 GP19 (MOSI) -> MCP2515 SI
 *   Pico 2 GP16 (MISO) -> MCP2515 SO
 *   Pico 2 GP17 (CS)   -> MCP2515 CS
 *   Pico 2 GP20 (IRQ)  <- MCP2515 INT (active low, open-drain -> pull-up)
 *
 * Onboard sensors/IO used by this node:
 *   GP26 / ADC0        <- 10k potentiometer (simulated load / RPM input)
 *   ADC channel 4       -- RP2350 internal die temperature sensor
 *   GP25                -- onboard status LED (heartbeat / state indicator)
 *   GP14                -- fault indicator LED (external, active high)
 *   GP15                -- push button (active low, pulled up) - manual
 *                          diagnostic / fault-injection trigger
 */
#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

/* Note: deliberately no Pico SDK includes here - this header is just
 * numeric constants, so it can also be included by host-side unit tests
 * (tests/test_fault_manager.c etc.) that link against mocks instead of
 * real hardware. */

/* ---- SPI bus used for the MCP2515 ---- */
#define BOARD_SPI_PORT          spi0
#define BOARD_SPI_BAUDRATE_HZ   (10 * 1000 * 1000)   /* MCP2515 max SPI = 10 MHz */

#define BOARD_PIN_SPI_SCK       18
#define BOARD_PIN_SPI_MOSI      19
#define BOARD_PIN_SPI_MISO      16
#define BOARD_PIN_SPI_CS        17
#define BOARD_PIN_MCP_INT       20   /* MCP2515 INT -> GPIO IRQ, active low */

/* ---- MCP2515 crystal on the breakout board ----
 * Most cheap MCP2515+TJA1050 breakout modules ship with an 8 MHz can.
 * Change to MCP2515_OSC_16MHZ if your module uses a 16 MHz crystal
 * (check the crystal can marking before wiring anything up).
 */
#define BOARD_MCP2515_OSC_8MHZ   1
#define BOARD_MCP2515_OSC_16MHZ  0

/* ---- Onboard / breadboard peripherals ---- */
#define BOARD_PIN_LED_STATUS     25   /* Pico 2 onboard LED */
#define BOARD_PIN_LED_FAULT      14   /* external fault LED, active-high */
#define BOARD_PIN_BUTTON_TRIGGER 15   /* active-low, internal pull-up */

#define BOARD_ADC_POT_GPIO       26   /* ADC0 */
#define BOARD_ADC_POT_CHANNEL    0
#define BOARD_ADC_TEMP_CHANNEL   4    /* internal temperature sensor */

/* ---- CAN bus parameters ---- */
#define BOARD_CAN_BITRATE_BPS    500000

/* ---- Node identity ----
 * Each physical node on the bus must have a unique NODE_ID (1..254).
 * Override at build time with -DBOARD_NODE_ID=<n> for a second unit,
 * e.g. `cmake -DNODE_ID=2 ..` (see top level CMakeLists.txt).
 */
#ifndef BOARD_NODE_ID
#define BOARD_NODE_ID            1
#endif

#endif /* BOARD_CONFIG_H */
