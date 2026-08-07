// w25qxx.h — W25Qxx SPI NOR Flash driver
// SPI1, CS = GP9
// Supports W25Q16 (2MB), W25Q32 (4MB), W25Q64 (8MB), W25Q128 (16MB)
//
// Wiring:
//   VCC  → 3.3V
//   GND  → GND
//   CLK  → GP10 (SPI1 SCK,  shared with OLED)
//   DI   → GP11 (SPI1 MOSI, shared with OLED)
//   DO   → GP12 (SPI1 MISO, W25Qxx only — OLED has no MISO)
//   CS   → GP9  (dedicated chip-select)
//   WP   → 3.3V (write-protect disabled)
//   HOLD → 3.3V (hold disabled — MUST be HIGH)
//
// IMPORTANT: WP and HOLD must both be tied to 3.3V.
// If HOLD is left floating/LOW the chip freezes mid-transfer.

#ifndef W25QXX_H
#define W25QXX_H

#include <stdint.h>
#include <stdbool.h>
#include "frame.h"          // flash_frame_t lives here

// ── Initialisation ────────────────────────────────────────────────────────

// Initialise SPI1 and verify flash is present.
// Reads JEDEC ID — returns false if manufacturer ID is not 0xEF (Winbond).
bool     w25qxx_init(void);

// Return flash capacity in bytes (determined from JEDEC ID at init).
uint32_t w25qxx_capacity(void);

// ── Low-level read / erase / write ────────────────────────────────────────

// Read `len` bytes from 24-bit `addr` into `buf`. No size restriction.
void     w25qxx_read(uint32_t addr, uint8_t *buf, uint32_t len);

// Erase one 4 KB sector (addr must be sector-aligned: addr & ~0xFFF == addr).
// Blocks until erase completes (~400 ms worst case).
bool     w25qxx_sector_erase(uint32_t addr);

// Program up to 256 bytes into one page (addr must be page-aligned within sector).
// The target area MUST have been erased first (flash can only clear bits, not set).
bool     w25qxx_page_program(uint32_t addr, const uint8_t *data, uint16_t len);

// ── Frame-level API (used by main.c) ──────────────────────────────────────

// Write one flash_frame_t to the next available address.
// Automatically erases sectors as needed.
// Returns false if flash is full.
bool     w25qxx_write_frame(const flash_frame_t *f);

// Read frame at index i (0-based) into *f.
// Returns false if index exceeds stored count or CRC fails.
bool     w25qxx_read_frame(uint32_t index, flash_frame_t *f);

// Return number of frames written since last erase.
uint32_t w25qxx_frame_count(void);

// Return maximum number of frames that fit in available flash.
uint32_t w25qxx_max_frames(void);

// Erase all data sectors and reset write pointer to FLASH_DATA_START.
// Also erases the header sector.
bool     w25qxx_erase_all(void);

// Dump all stored frames as CSV over USB serial.
void     w25qxx_dump_csv(void);

#endif // W25QXX_H