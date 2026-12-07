/**
 * @file spi.c
 * @brief RP2350 SPI0 bring-up dedicated to the MCP2515 CAN controller.
 */
#include "drivers/spi.h"
#include "board/board_config.h"

#include "hardware/spi.h"
#include "hardware/gpio.h"

void spi_drv_init(void)
{
    spi_init(BOARD_SPI_PORT, BOARD_SPI_BAUDRATE_HZ);
    spi_set_format(BOARD_SPI_PORT,
                    8,                 /* 8 data bits            */
                    SPI_CPOL_0,        /* MCP2515 requires mode 0 */
                    SPI_CPHA_0,
                    SPI_MSB_FIRST);

    gpio_set_function(BOARD_PIN_SPI_SCK,  GPIO_FUNC_SPI);
    gpio_set_function(BOARD_PIN_SPI_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(BOARD_PIN_SPI_MISO, GPIO_FUNC_SPI);

    /* Chip select is bit-banged (not the hardware CS) so we retain full
     * control over the exact SPI transaction framing the MCP2515 needs. */
    gpio_init(BOARD_PIN_SPI_CS);
    gpio_set_dir(BOARD_PIN_SPI_CS, GPIO_OUT);
    gpio_put(BOARD_PIN_SPI_CS, 1);
}

void spi_drv_cs_select(void)
{
    gpio_put(BOARD_PIN_SPI_CS, 0);
}

void spi_drv_cs_deselect(void)
{
    gpio_put(BOARD_PIN_SPI_CS, 1);
}

void spi_drv_transfer(const uint8_t *tx, uint8_t *rx, size_t len)
{
    if (len == 0) {
        return;
    }

    if (tx != NULL && rx != NULL) {
        spi_write_read_blocking(BOARD_SPI_PORT, tx, rx, len);
    } else if (tx != NULL) {
        spi_write_blocking(BOARD_SPI_PORT, tx, len);
    } else if (rx != NULL) {
        spi_read_blocking(BOARD_SPI_PORT, 0x00, rx, len);
    }
}

void spi_drv_write(const uint8_t *tx, size_t len)
{
    spi_drv_transfer(tx, NULL, len);
}

uint8_t spi_drv_write_read_byte(uint8_t tx)
{
    uint8_t rx = 0;
    spi_write_read_blocking(BOARD_SPI_PORT, &tx, &rx, 1);
    return rx;
}
