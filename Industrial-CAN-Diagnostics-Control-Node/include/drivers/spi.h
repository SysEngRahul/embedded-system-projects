/**
 * @file spi.h
 * @brief Thin hardware-abstraction layer around the RP2350 SPI peripheral,
 *        dedicated to talking to the MCP2515. Keeps the MCP2515 driver
 *        free of any Pico-SDK-specific calls so it stays portable.
 */
#ifndef DRV_SPI_H
#define DRV_SPI_H

#include <stdint.h>
#include <stddef.h>

/** Initialise the SPI peripheral and CS GPIO used for the MCP2515. */
void spi_drv_init(void);

/** Assert (drive low) the MCP2515 chip-select line. */
void spi_drv_cs_select(void);

/** De-assert (drive high) the MCP2515 chip-select line. */
void spi_drv_cs_deselect(void);

/**
 * Full-duplex SPI transfer.
 * @param tx   bytes to transmit (may be NULL if len == 0)
 * @param rx   buffer to receive into (may be NULL to discard)
 * @param len  number of bytes to transfer
 */
void spi_drv_transfer(const uint8_t *tx, uint8_t *rx, size_t len);

/** Convenience: transmit-only transfer. */
void spi_drv_write(const uint8_t *tx, size_t len);

/** Convenience: write a single byte and read the shifted-in reply byte. */
uint8_t spi_drv_write_read_byte(uint8_t tx);

#endif /* DRV_SPI_H */
