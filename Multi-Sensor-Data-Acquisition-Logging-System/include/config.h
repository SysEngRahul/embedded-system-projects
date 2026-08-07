// config.h — DAQ System (Pico 2 / RP2350)
// Devices: ADXL345 (SPI0) · W25Qxx Flash (SPI1) · SSD1306 OLED (SPI1, separate CS)
//          DS3231 RTC (I2C0) · ADS1115 ADC (I2C0) · DHT11 (GPIO)
//
// Bus summary:
//   SPI0  — ADXL345 only
//   SPI1  — W25Qxx Flash  +  SSD1306 OLED  (different CS pins, shared SCK/MOSI)
//   I2C0  — DS3231 (0x68) +  ADS1115 (0x48)
//   GPIO  — DHT11 (GP2)
//   USB   — stdio / debug / commands (no FTDI needed)

#ifndef CONFIG_H
#define CONFIG_H

#include "pico/stdlib.h"
#include "hardware/spi.h"
#include "hardware/i2c.h"

// ── SPI0 : ADXL345 accelerometer ──────────────────────────────────────────
#define SPI0_PORT           spi0
#define SPI0_SCK            18      // pin 24
#define SPI0_MOSI           19      // pin 25
#define SPI0_MISO           16      // pin 21
#define ADXL345_CS          17      // pin 22  active LOW
                                    // ADXL345 SDO → GND  (selects SPI mode)

// ── SPI1 : W25Qxx Flash  +  SSD1306 OLED (shared SCK/MOSI, separate CS) ──
// Both devices share the SPI1 bus lines.
// Only one CS is pulled LOW at a time — the other stays HIGH (deselected).
// OLED is write-only so MISO is only used by W25Qxx.
#define SPI1_PORT           spi1
#define SPI1_SCK            10      // pin 14  shared clock
#define SPI1_MOSI           11      // pin 15  shared MOSI
#define SPI1_MISO           12      // pin 16  W25Qxx DO only (OLED has no MISO)

// W25Qxx Flash chip-select
#define W25Q_CS             9       // pin 12  active LOW
                                    // W25Qxx WP   → 3V3 (write-protect OFF)
                                    // W25Qxx HOLD → 3V3 (hold disabled)

// SSD1306 OLED control pins (7-pin SPI module: GND VCC D0 D1 RES DC CS)
#define OLED_CS             13      // pin 17  active LOW
#define OLED_DC             14      // pin 19  0=command 1=data
#define OLED_RST            15      // pin 20  active LOW reset

// ── I2C0 : DS3231 RTC  +  ADS1115 ADC ─────────────────────────────────────
#define I2C0_PORT           i2c0
#define I2C0_SDA            4       // pin 6
#define I2C0_SCL            5       // pin 7
#define DS3231_ADDR         0x68    // A0 A1 A2 all LOW (default)
#define ADS1115_ADDR        0x48    // ADDR pin → GND

// ── DHT11 single-wire ─────────────────────────────────────────────────────
#define DHT11_PIN           2       // pin 4   + 10kΩ pull-up to 3V3

// ── Timing ────────────────────────────────────────────────────────────────
#define SAMPLE_INTERVAL_MS      2000    // 2 s between frames
#define RTC_TEMP_READ_EVERY     10      // read DS3231 onboard temp every N frames

// ── Bus speeds ────────────────────────────────────────────────────────────
#define I2C0_FREQ_HZ        100000  // 100 kHz  (DS3231 + ADS1115)
#define SPI0_FREQ_HZ        2000000 // 2 MHz    (ADXL345 max 5 MHz)
#define SPI1_FREQ_HZ        8000000 // 8 MHz    (W25Qxx max 80 MHz; OLED max 10 MHz)

// ── OLED dimensions ───────────────────────────────────────────────────────
#define OLED_WIDTH          128
#define OLED_HEIGHT         64

// ── W25Qxx Flash layout ───────────────────────────────────────────────────
// Sector = 4096 bytes, Page = 256 bytes
// Reserve sector 0 (0x000000–0x000FFF) for header/metadata.
// Data frames start at sector 1 (0x001000).
//
// Frame size = 28 bytes → frames per sector = 4096/28 = 146
// W25Q16: 2 MB → ~71,000 frames (~39 hours at 2 s/frame)
// W25Q32: 4 MB → ~142,000 frames (~78 hours)
// W25Q64: 8 MB → ~284,000 frames (~6.5 days)
#define FLASH_HEADER_ADDR       0x000000UL
#define FLASH_DATA_START        0x001000UL  // sector 1
#define FLASH_SECTOR_SIZE       4096
#define FLASH_PAGE_SIZE         256

// ── ADS1115 ───────────────────────────────────────────────────────────────
// PGA = ±4.096 V  →  1 LSB = 0.125 mV
// All 4 channels read each frame (single-ended vs GND)
#define ADS1115_PGA_MV          4096.0f     // full-scale millivolts
#define ADS1115_LSB_MV          0.125f      // mV per count

#endif // CONFIG_H