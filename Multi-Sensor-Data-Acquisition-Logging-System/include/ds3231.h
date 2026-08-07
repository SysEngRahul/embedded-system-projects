// ds3231.h — Single DS3231 RTC Driver
// I2C1, address 0x68. Provides calendar time, Unix timestamp,
// onboard temperature, and a UART set-time command parser.

#ifndef DS3231_H
#define DS3231_H

#include <stdint.h>
#include <stdbool.h>

// ── Calendar time ──────────────────────────────────────────────────────────
typedef struct {
    uint8_t seconds;    // 0-59
    uint8_t minutes;    // 0-59
    uint8_t hours;      // 0-23 (24-hour mode)
    uint8_t day;        // 1-7  (day of week; 1 = Monday)
    uint8_t date;       // 1-31
    uint8_t month;      // 1-12
    uint8_t year;       // 0-99 (offset from 2000; e.g. 24 = 2024)
} ds3231_time_t;

// Initialise I2C1 and verify DS3231 is responding.
// Returns true if the module acknowledged on the bus.
bool ds3231_init(void);

// Read current time into *t. Returns false on I2C failure.
bool ds3231_read_time(ds3231_time_t *t);

// Write time to DS3231. Returns false on I2C failure.
bool ds3231_set_time(const ds3231_time_t *t);

// Read onboard temperature (±0.25 °C). Returns false on failure.
bool ds3231_read_temp(float *temp_c);

// Convert ds3231_time_t → Unix timestamp (seconds since 1970-01-01 UTC).
uint32_t ds3231_to_unix(const ds3231_time_t *t);

// Convert Unix timestamp → ds3231_time_t (UTC).
void ds3231_from_unix(uint32_t unix_ts, ds3231_time_t *t);

// Set DS3231 from a Unix timestamp directly.
bool ds3231_set_from_unix(uint32_t unix_ts);

// Get current time as Unix timestamp. Returns 0 on failure.
uint32_t ds3231_now(void);

// Format ds3231_time_t as "YYYY-MM-DD HH:MM:SS" into buf (>= 20 bytes).
void ds3231_format(const ds3231_time_t *t, char *buf);

// Parse a UART "SET" command and apply it to the DS3231.
// Expected format: "SET 2024-11-15 13:45:00\r\n"
// Returns true if parsed and written successfully.
bool ds3231_parse_set_cmd(const char *cmd);

#endif // DS3231_H