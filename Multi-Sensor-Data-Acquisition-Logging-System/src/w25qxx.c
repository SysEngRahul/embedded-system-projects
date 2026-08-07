// w25qxx.c — W25Qxx SPI NOR Flash driver
// SPI1: GP10=SCK  GP11=MOSI  GP12=MISO  GP9=CS
// Shares SPI1 bus with SSD1306 OLED (different CS pin).

#include "w25qxx.h"
#include "config.h"
#include "ds3231.h"         // ds3231_from_unix, ds3231_format (for CSV dump)
#include "ads1115.h"        // ads1115_to_mv (for CSV dump)
#include "hardware/spi.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"
#include <stdio.h>
#include <string.h>

// ── W25Qxx instruction set ─────────────────────────────────────────────────
#define CMD_WRITE_ENABLE    0x06
#define CMD_WRITE_DISABLE   0x04
#define CMD_READ_STATUS1    0x05
#define CMD_PAGE_PROGRAM    0x02
#define CMD_READ_DATA       0x03
#define CMD_SECTOR_ERASE    0x20    // 4 KB
#define CMD_CHIP_ERASE      0xC7
#define CMD_JEDEC_ID        0x9F
#define CMD_POWER_DOWN      0xB9
#define CMD_RELEASE_PD      0xAB

#define STATUS_BUSY         0x01    // bit 0 of status register 1

// ── Internal state ─────────────────────────────────────────────────────────
static uint32_t _capacity    = 0;       // bytes, from JEDEC ID
static uint32_t _write_ptr   = FLASH_DATA_START;
static uint32_t _frame_count = 0;
static bool     _full        = false;

// ── CS helpers ─────────────────────────────────────────────────────────────
// OLED CS (GP13) must stay HIGH while flash is selected, and vice versa.
// We never touch OLED_CS here — it is managed by ssd1306.c.
// The key rule: W25Q_CS LOW means flash is selected; OLED_CS stays HIGH.
static inline void cs_on(void)  { gpio_put(W25Q_CS, 0); }
static inline void cs_off(void) { gpio_put(W25Q_CS, 1); }

// ── Wait for flash to finish (poll BUSY bit) ───────────────────────────────
static void wait_ready(void) {
    uint8_t cmd = CMD_READ_STATUS1;
    uint8_t status;
    do {
        cs_on();
        spi_write_blocking(SPI1_PORT, &cmd, 1);
        spi_read_blocking(SPI1_PORT, 0xFF, &status, 1);
        cs_off();
        if (status & STATUS_BUSY) sleep_us(100);
    } while (status & STATUS_BUSY);
}

static void write_enable(void) {
    uint8_t cmd = CMD_WRITE_ENABLE;
    cs_on();
    spi_write_blocking(SPI1_PORT, &cmd, 1);
    cs_off();
}

// ── Capacity from JEDEC capacity byte ─────────────────────────────────────
static uint32_t capacity_from_jedec(uint8_t cap_byte) {
    // Winbond capacity byte: 0x14=W25Q16 0x15=W25Q32 0x16=W25Q64 0x17=W25Q128
    if (cap_byte < 0x14 || cap_byte > 0x18) return 0;
    return 1UL << cap_byte;     // 2^cap_byte bytes
}

// ── Sector address helpers ─────────────────────────────────────────────────
static inline uint32_t sector_base(uint32_t addr) {
    return addr & ~(uint32_t)(FLASH_SECTOR_SIZE - 1);
}

// ── Public: init ──────────────────────────────────────────────────────────
bool w25qxx_init(void) {
    // SPI1 init — NOTE: OLED also uses SPI1.
    // spi_init is idempotent in the Pico SDK if already initialised,
    // but we call it here to set the correct format for flash (mode 0).
    // The OLED uses mode 0 too, so no conflict.
    spi_init(SPI1_PORT, SPI1_FREQ_HZ);
    spi_set_format(SPI1_PORT, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);

    gpio_set_function(SPI1_SCK,  GPIO_FUNC_SPI);
    gpio_set_function(SPI1_MOSI, GPIO_FUNC_SPI);
    gpio_set_function(SPI1_MISO, GPIO_FUNC_SPI);

    gpio_init(W25Q_CS);
    gpio_set_dir(W25Q_CS, GPIO_OUT);
    gpio_put(W25Q_CS, 1);   // deselect

    sleep_ms(5);

    // Release from power-down (safe to call even if not in power-down)
    uint8_t rel = CMD_RELEASE_PD;
    cs_on(); spi_write_blocking(SPI1_PORT, &rel, 1); cs_off();
    sleep_us(3);

    // Read JEDEC ID
    uint8_t cmd = CMD_JEDEC_ID;
    uint8_t id[3] = {0};
    cs_on();
    spi_write_blocking(SPI1_PORT, &cmd, 1);
    spi_read_blocking(SPI1_PORT, 0xFF, id, 3);
    cs_off();

    if (id[0] != 0xEF) {
        // Not a Winbond device — check WP and HOLD pins tied to 3V3
        printf("[FLASH] JEDEC MFR=0x%02X (expected 0xEF Winbond)\n", id[0]);
        printf("[FLASH] Check: WP→3V3  HOLD→3V3  CS→GP9  SCK→GP10\n");
        return false;
    }

    _capacity = capacity_from_jedec(id[2]);
    printf("[FLASH] W25Q found: MFR=0x%02X DEV=0x%02X%02X  %lu KB\n",
           id[0], id[1], id[2], _capacity / 1024);

    // Scan write pointer — find first unprogrammed frame slot
    // (flash erases to 0xFF; the unix_ts MSB of a blank slot = 0xFF)
    _frame_count = 0;
    _write_ptr   = FLASH_DATA_START;
    uint32_t max = w25qxx_max_frames();

    for (uint32_t i = 0; i < max; i++) {
        uint32_t addr = FLASH_DATA_START + i * sizeof(flash_frame_t);
        uint8_t  probe = 0;
        w25qxx_read(addr, &probe, 1);
        if (probe == 0xFF) {
            // Blank slot found — this is where next write goes
            _write_ptr   = addr;
            _frame_count = i;
            break;
        }
        if (i == max - 1) {
            // All slots used
            _frame_count = max;
            _write_ptr   = addr + sizeof(flash_frame_t);
            _full        = true;
        }
    }

    printf("[FLASH] %lu frames stored, %lu slots remain\n",
           _frame_count, _full ? 0UL : (max - _frame_count));
    return true;
}

uint32_t w25qxx_capacity(void)    { return _capacity; }
uint32_t w25qxx_frame_count(void) { return _frame_count; }
uint32_t w25qxx_max_frames(void) {
    if (_capacity == 0) return 0;
    uint32_t data_bytes = _capacity - FLASH_DATA_START;
    return data_bytes / sizeof(flash_frame_t);
}

// ── Read ───────────────────────────────────────────────────────────────────
void w25qxx_read(uint32_t addr, uint8_t *buf, uint32_t len) {
    uint8_t cmd[4] = {
        CMD_READ_DATA,
        (uint8_t)(addr >> 16),
        (uint8_t)(addr >>  8),
        (uint8_t)(addr      )
    };
    cs_on();
    spi_write_blocking(SPI1_PORT, cmd, 4);
    spi_read_blocking(SPI1_PORT, 0xFF, buf, len);
    cs_off();
}

// ── Sector erase (4 KB) ───────────────────────────────────────────────────
bool w25qxx_sector_erase(uint32_t addr) {
    write_enable();
    uint8_t cmd[4] = {
        CMD_SECTOR_ERASE,
        (uint8_t)(addr >> 16),
        (uint8_t)(addr >>  8),
        (uint8_t)(addr      )
    };
    cs_on();
    spi_write_blocking(SPI1_PORT, cmd, 4);
    cs_off();
    wait_ready();   // sector erase: typ 45 ms, max 400 ms
    return true;
}

// ── Page program (up to 256 bytes, must not cross page boundary) ───────────
bool w25qxx_page_program(uint32_t addr, const uint8_t *data, uint16_t len) {
    if (len == 0 || len > FLASH_PAGE_SIZE) return false;
    write_enable();
    uint8_t cmd[4] = {
        CMD_PAGE_PROGRAM,
        (uint8_t)(addr >> 16),
        (uint8_t)(addr >>  8),
        (uint8_t)(addr      )
    };
    cs_on();
    spi_write_blocking(SPI1_PORT, cmd, 4);
    spi_write_blocking(SPI1_PORT, data, len);
    cs_off();
    wait_ready();   // page program: typ 0.4 ms, max 3 ms
    return true;
}

// ── Write frame ────────────────────────────────────────────────────────────
// A 28-byte frame fits entirely within a 256-byte page.
// We only need to erase a sector when we first enter it.
bool w25qxx_write_frame(const flash_frame_t *f) {
    if (_full) return false;

    uint32_t addr = _write_ptr;

    // If this address is the start of a new sector, erase it first
    if ((addr % FLASH_SECTOR_SIZE) == 0) {
        w25qxx_sector_erase(addr);
    }

    // Verify frame fits within current page (it always will for 28-byte frames,
    // but check anyway to guard against config changes)
    uint32_t page_offset = addr % FLASH_PAGE_SIZE;
    if (page_offset + sizeof(flash_frame_t) > FLASH_PAGE_SIZE) {
        // Straddles page boundary — advance to next page start
        addr = (addr + FLASH_PAGE_SIZE - 1) & ~(uint32_t)(FLASH_PAGE_SIZE - 1);
        // Check if new page is in a fresh sector
        if ((addr % FLASH_SECTOR_SIZE) == 0) {
            w25qxx_sector_erase(addr);
        }
    }

    if (!w25qxx_page_program(addr, (const uint8_t *)f, sizeof(flash_frame_t)))
        return false;

    _write_ptr    = addr + sizeof(flash_frame_t);
    _frame_count += 1;

    // Check if next write would exceed capacity
    if (_write_ptr + sizeof(flash_frame_t) > _capacity)
        _full = true;

    return true;
}

// ── Read frame by index ────────────────────────────────────────────────────
bool w25qxx_read_frame(uint32_t index, flash_frame_t *f) {
    if (index >= _frame_count) return false;
    uint32_t addr = FLASH_DATA_START + index * sizeof(flash_frame_t);
    w25qxx_read(addr, (uint8_t *)f, sizeof(flash_frame_t));
    // Validate CRC
    uint16_t expected = flash_frame_crc(f);
    if (f->crc != expected) {
        printf("[FLASH] CRC error frame %lu: got 0x%04X expected 0x%04X\n",
               (unsigned long)index, f->crc, expected);
        return false;
    }
    return true;
}

// ── Erase all ──────────────────────────────────────────────────────────────
bool w25qxx_erase_all(void) {
    if (_capacity == 0) return false;
    printf("[FLASH] Chip erase started (~30 s for W25Q64)...\n");
    write_enable();
    uint8_t cmd = CMD_CHIP_ERASE;
    cs_on();
    spi_write_blocking(SPI1_PORT, &cmd, 1);
    cs_off();
    wait_ready();   // chip erase: W25Q16=6s, W25Q32=12s, W25Q64=30s max
    _write_ptr   = FLASH_DATA_START;
    _frame_count = 0;
    _full        = false;
    printf("[FLASH] Erase complete. %lu slots ready.\n", w25qxx_max_frames());
    return true;
}

// ── CSV dump ───────────────────────────────────────────────────────────────
void w25qxx_dump_csv(void) {
    printf("# W25Qxx dump: %lu frames  %lu bytes each\n",
           (unsigned long)_frame_count,
           (unsigned long)sizeof(flash_frame_t));
    printf("index,datetime,unix_ts,"
           "ax,ay,az,ax_g,ay_g,az_g,"
           "temp_C,hum_rh,rtc_temp_C,"
           "ch0_mV,ch1_mV,ch2_mV,ch3_mV,"
           "dht_ok,accel_ok,adc_ok,crc\n");

    uint32_t good = 0, bad = 0;
    for (uint32_t i = 0; i < _frame_count; i++) {
        flash_frame_t f;
        if (!w25qxx_read_frame(i, &f)) {
            printf("%lu,,,,,,,,,,,,,,,,,CRC_ERROR\n", (unsigned long)i);
            bad++;
            continue;
        }
        ds3231_time_t t;
        ds3231_from_unix(f.unix_ts, &t);
        char ts[20];
        ds3231_format(&t, ts);

        printf("%lu,%s,%lu,"
               "%d,%d,%d,%.3f,%.3f,%.3f,"
               "%u,%u,%.2f,"
               "%.2f,%.2f,%.2f,%.2f,"
               "%u,%u,%u,0x%04X\n",
               (unsigned long)i,
               ts,
               (unsigned long)f.unix_ts,
               f.accel_x, f.accel_y, f.accel_z,
               f.accel_x / 128.0f,
               f.accel_y / 128.0f,
               f.accel_z / 128.0f,
               f.temp_c,
               f.hum_rh,
               (float)f.rtc_temp_raw / 100.0f,
               ads1115_to_mv(f.adc_ch0),
               ads1115_to_mv(f.adc_ch1),
               ads1115_to_mv(f.adc_ch2),
               ads1115_to_mv(f.adc_ch3),
               (unsigned)(f.status & 0x01),
               (unsigned)((f.status >> 1) & 0x01),
               (unsigned)((f.status >> 2) & 0x01),
               f.crc);
        good++;
    }
    printf("# Done: %lu OK  %lu CRC errors\n",
           (unsigned long)good, (unsigned long)bad);
}