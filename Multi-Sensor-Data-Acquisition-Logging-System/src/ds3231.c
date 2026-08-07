// ds3231.c — Single DS3231 RTC Driver
// Raspberry Pi Pico 2 (RP2350), Pico SDK
// I2C0: SDA=GP4, SCL=GP5, address 0x68

#include "ds3231.h"
#include "config.h"
#include "hardware/i2c.h"
#include "hardware/gpio.h"
#include "pico/stdlib.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// ── DS3231 register addresses ──────────────────────────────────────────────
#define REG_SECONDS     0x00    // BCD seconds   (bit7 = oscillator stop flag)
#define REG_MINUTES     0x01    // BCD minutes
#define REG_HOURS       0x02    // BCD hours (bit6=0 forces 24h mode)
#define REG_DAY         0x03    // day of week 1-7
#define REG_DATE        0x04    // BCD date 01-31
#define REG_MONTH       0x05    // BCD month 01-12 (bit7 = century)
#define REG_YEAR        0x06    // BCD year 00-99 (relative to 2000)
#define REG_CTRL        0x0E    // control register
#define REG_STATUS      0x0F    // status register (bit7 = OSF)
#define REG_TEMP_MSB    0x11    // temperature integer (signed 8-bit)
#define REG_TEMP_LSB    0x12    // temperature fraction (bits[7:6] × 0.25 °C)

// ── BCD conversion helpers ─────────────────────────────────────────────────
static inline uint8_t bcd_to_dec(uint8_t b) { return (b >> 4) * 10 + (b & 0x0F); }
static inline uint8_t dec_to_bcd(uint8_t d) { return ((d / 10) << 4) | (d % 10); }

// ── Days-per-month table (non-leap year) ──────────────────────────────────
static const uint8_t days_in_month[12] = {
    31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31
};

static bool is_leap(uint16_t y) {
    return ((y % 4 == 0) && (y % 100 != 0)) || (y % 400 == 0);
}

// ── Low-level I2C helpers ──────────────────────────────────────────────────

// Write `len` bytes from `data` starting at DS3231 register `reg`.
static bool i2c_write_reg(uint8_t reg, const uint8_t *data, uint8_t len) {
    // Prepend register address to the write buffer
    uint8_t buf[16];
    if (len > 15) return false;
    buf[0] = reg;
    memcpy(buf + 1, data, len);
    return i2c_write_blocking(I2C0_PORT, DS3231_ADDR, buf, len + 1, false) == (len + 1);
}

// Read `len` bytes from DS3231 starting at register `reg` into `dst`.
static bool i2c_read_reg(uint8_t reg, uint8_t *dst, uint8_t len) {
    // Write register pointer, keep bus for repeated start
    if (i2c_write_blocking(I2C0_PORT, DS3231_ADDR, &reg, 1, true) != 1)
        return false;
    return i2c_read_blocking(I2C0_PORT, DS3231_ADDR, dst, len, false) == len;
}

// ── Public API ─────────────────────────────────────────────────────────────

bool ds3231_init(void) {
    // Initialise I2C0 at 400 kHz fast-mode
    i2c_init(I2C0_PORT, 400 * 1000);
    gpio_set_function(I2C0_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C0_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(I2C0_SDA);    // DS3231 needs pull-ups; onboard resistors
    gpio_pull_up(I2C0_SCL);    // on most breakout modules handle this too

    sleep_ms(10);

    // Probe: attempt a zero-byte write to verify ACK
    uint8_t probe = REG_SECONDS;
    bool ok = (i2c_write_blocking(I2C0_PORT, DS3231_ADDR, &probe, 1, false) == 1);

    if (ok) {
        // Clear the Oscillator Stop Flag (OSF) in status register if set.
        // OSF is set when the DS3231 lost power and the clock may be wrong.
        uint8_t status;
        if (i2c_read_reg(REG_STATUS, &status, 1)) {
            if (status & 0x80) {
                printf("[RTC] WARNING: Oscillator stop flag set — time may be invalid.\r\n");
                printf("[RTC] Send: SET YYYY-MM-DD HH:MM:SS to calibrate.\r\n");
                // Clear OSF
                status &= ~0x80;
                i2c_write_reg(REG_STATUS, &status, 1);
            }
        }
        // Disable SQW output, enable oscillator (CTRL defaults are fine;
        // explicitly write 0x00 to disable alarms and square wave output)
        uint8_t ctrl = 0x00;
        i2c_write_reg(REG_CTRL, &ctrl, 1);
    }

    return ok;
}

bool ds3231_read_time(ds3231_time_t *t) {
    uint8_t raw[7];
    if (!i2c_read_reg(REG_SECONDS, raw, 7)) return false;

    t->seconds = bcd_to_dec(raw[0] & 0x7F);    // mask oscillator stop bit
    t->minutes = bcd_to_dec(raw[1] & 0x7F);
    t->hours   = bcd_to_dec(raw[2] & 0x3F);    // mask 12/24 and am/pm bits
    t->day     = bcd_to_dec(raw[3] & 0x07);
    t->date    = bcd_to_dec(raw[4] & 0x3F);
    t->month   = bcd_to_dec(raw[5] & 0x1F);    // mask century bit
    t->year    = bcd_to_dec(raw[6]);
    return true;
}

bool ds3231_set_time(const ds3231_time_t *t) {
    uint8_t raw[7];
    raw[0] = dec_to_bcd(t->seconds);
    raw[1] = dec_to_bcd(t->minutes);
    raw[2] = dec_to_bcd(t->hours);             // bit6=0 → 24h mode preserved
    raw[3] = dec_to_bcd(t->day);
    raw[4] = dec_to_bcd(t->date);
    raw[5] = dec_to_bcd(t->month);
    raw[6] = dec_to_bcd(t->year);

    if (!i2c_write_reg(REG_SECONDS, raw, 7)) return false;

    // Clear OSF since we just set a valid time
    uint8_t status;
    if (i2c_read_reg(REG_STATUS, &status, 1)) {
        status &= ~0x80;
        i2c_write_reg(REG_STATUS, &status, 1);
    }
    return true;
}

bool ds3231_read_temp(float *temp_c) {
    // Force a temperature conversion (set CONV bit in control register)
    uint8_t ctrl;
    if (!i2c_read_reg(REG_CTRL, &ctrl, 1)) return false;
    ctrl |= 0x20;   // CONV bit
    i2c_write_reg(REG_CTRL, &ctrl, 1);
    sleep_ms(4);    // conversion takes up to 2 ms per datasheet; 4 ms margin

    uint8_t raw[2];
    if (!i2c_read_reg(REG_TEMP_MSB, raw, 2)) return false;

    // MSB: signed 8-bit integer part
    // LSB bits [7:6]: fractional part (each bit = 0.25 °C)
    int8_t  integer  = (int8_t)raw[0];
    uint8_t fraction = (raw[1] >> 6) & 0x03;

    *temp_c = (float)integer + (fraction * 0.25f);
    return true;
}

// ── Unix timestamp conversion ──────────────────────────────────────────────
// Implements a straightforward day-counting algorithm.
// DS3231 year is offset from 2000; Unix epoch starts 1970-01-01.

uint32_t ds3231_to_unix(const ds3231_time_t *t) {
    uint16_t year  = 2000 + t->year;
    uint8_t  month = t->month;
    uint8_t  day   = t->date;

    // Count days from 1970-01-01 to start of given year
    uint32_t days = 0;
    for (uint16_t y = 1970; y < year; y++) {
        days += is_leap(y) ? 366 : 365;
    }

    // Add days for months elapsed in the current year
    for (uint8_t m = 1; m < month; m++) {
        days += days_in_month[m - 1];
        if (m == 2 && is_leap(year)) days++;
    }

    // Add days elapsed in current month (date is 1-based)
    days += (uint32_t)(day - 1);

    return days * 86400UL
         + (uint32_t)t->hours   * 3600UL
         + (uint32_t)t->minutes * 60UL
         + (uint32_t)t->seconds;
}

void ds3231_from_unix(uint32_t unix_ts, ds3231_time_t *t) {
    // Break out time-of-day
    t->seconds = unix_ts % 60;  unix_ts /= 60;
    t->minutes = unix_ts % 60;  unix_ts /= 60;
    t->hours   = unix_ts % 24;  unix_ts /= 24;

    // unix_ts now = days since 1970-01-01
    // Compute day of week (1970-01-01 was a Thursday = day 4 in ISO Mon=1)
    t->day = (uint8_t)((unix_ts + 3) % 7) + 1;  // 1=Mon ... 7=Sun

    // Find year
    uint16_t year = 1970;
    while (1) {
        uint16_t days_in_year = is_leap(year) ? 366 : 365;
        if (unix_ts < days_in_year) break;
        unix_ts -= days_in_year;
        year++;
    }
    t->year = (uint8_t)(year - 2000);

    // Find month
    uint8_t month = 1;
    while (month <= 12) {
        uint8_t dim = days_in_month[month - 1];
        if (month == 2 && is_leap(year)) dim++;
        if (unix_ts < dim) break;
        unix_ts -= dim;
        month++;
    }
    t->month = month;
    t->date  = (uint8_t)(unix_ts + 1);   // date is 1-based
}

bool ds3231_set_from_unix(uint32_t unix_ts) {
    ds3231_time_t t;
    ds3231_from_unix(unix_ts, &t);
    return ds3231_set_time(&t);
}

uint32_t ds3231_now(void) {
    ds3231_time_t t;
    if (!ds3231_read_time(&t)) return 0;
    return ds3231_to_unix(&t);
}

void ds3231_format(const ds3231_time_t *t, char *buf) {
    // "YYYY-MM-DD HH:MM:SS" — buf must be at least 20 bytes
    snprintf(buf, 20, "%04u-%02u-%02u %02u:%02u:%02u",
             2000 + t->year, t->month, t->date,
             t->hours, t->minutes, t->seconds);
}

// ── UART set-time command parser ───────────────────────────────────────────
// Accepts: "SET 2024-11-15 13:45:00"
// Ignores leading/trailing whitespace and \r\n.

bool ds3231_parse_set_cmd(const char *cmd) {
    // Advance past leading spaces
    while (*cmd == ' ') cmd++;

    // Must start with "SET "
    if (strncmp(cmd, "SET ", 4) != 0) return false;
    cmd += 4;

    int yr, mo, da, hh, mm, ss;
    if (sscanf(cmd, "%d-%d-%d %d:%d:%d", &yr, &mo, &da, &hh, &mm, &ss) != 6)
        return false;

    // Basic range checks
    if (yr  < 2000 || yr  > 2099) return false;
    if (mo  < 1    || mo  > 12  ) return false;
    if (da  < 1    || da  > 31  ) return false;
    if (hh  < 0    || hh  > 23  ) return false;
    if (mm  < 0    || mm  > 59  ) return false;
    if (ss  < 0    || ss  > 59  ) return false;

    ds3231_time_t t;
    t.year    = (uint8_t)(yr - 2000);
    t.month   = (uint8_t)mo;
    t.date    = (uint8_t)da;
    t.hours   = (uint8_t)hh;
    t.minutes = (uint8_t)mm;
    t.seconds = (uint8_t)ss;

    // Compute day-of-week from the date
    uint32_t unix_ts = ds3231_to_unix(&t);
    ds3231_time_t tmp;
    ds3231_from_unix(unix_ts, &tmp);
    t.day = tmp.day;    // borrow the computed weekday

    return ds3231_set_time(&t);
}