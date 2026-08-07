// main.c — DAQ System (Pico 2 / RP2350)
// Devices: ADXL345 (SPI0) · W25Qxx Flash (SPI1) · SSD1306 OLED (SPI1)
//          DS3231 RTC (I2C0) · ADS1115 ADC (I2C0) · DHT11 (GPIO)
//
// USB Commands (type in Serial Monitor, press Enter):
//   SET YYYY-MM-DD HH:MM:SS  — set DS3231 RTC time
//   DUMP                     — print all flash frames as CSV
//   ERASE                    — chip-erase W25Qxx (slow — see note)
//   STATUS                   — print all sensor values + device states
//   READ N                   — print single frame number N
//
// OLED layout (128×64, 8 rows):
//   Row 0 : "  DAQ  PICO2  "           fixed title
//   Row 1 : "2025-04-21  28.8C"        date + RTC temp
//   Row 2 : "14:30:01  T:26C H:39%"   time + DHT11
//   Row 3 : "X:  12 Y:  -8 Z: 256"   ADXL raw counts
//   Row 4 : "Ax: 0.09  Ay:-0.06g"    accel in g
//   Row 5 : "A0:588 A1:588 mV"        ADS1115 ch0 ch1
//   Row 6 : "A2:590 A3:588 mV"        ADS1115 ch2 ch3
//   Row 7 : "F:42  Flash:42/71428"    frame + flash status

#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "config.h"
#include "frame.h"
#include "ds3231.h"
#include "adxl345.h"
#include "dht11.h"
#include "ads1115.h"
#include "w25qxx.h"
#include "ssd1306.h"

// ── USB command buffer ─────────────────────────────────────────────────────
#define CMD_BUF 64
static char cmd_buf[CMD_BUF];
static int  cmd_pos = 0;

// ── Cached sensor state (updated every frame) ─────────────────────────────
static ds3231_time_t  g_time;
static float          g_rtc_temp  = 0.0f;
static dht11_data_t   g_dht       = {0, 0};
static adxl345_data_t g_accel     = {0, 0, 0};
static int16_t        g_adc[4]    = {0, 0, 0, 0};
static uint32_t       g_frame_num = 0;
static bool           g_dht_ok    = false;
static bool           g_accel_ok  = false;
static bool           g_adc_ok    = false;
static bool           g_flash_ok  = false;

// ── Build flash_frame_t from current sensor state ─────────────────────────
static void build_frame(flash_frame_t *f) {
    memset(f, 0, sizeof(*f));
    f->unix_ts      = ds3231_to_unix(&g_time);
    f->accel_x      = g_accel.x;
    f->accel_y      = g_accel.y;
    f->accel_z      = g_accel.z;
    f->temp_c       = g_dht.temp_int;
    f->hum_rh       = g_dht.hum_int;
    f->rtc_temp_raw = (int16_t)(g_rtc_temp * 100.0f);
    f->adc_ch0      = g_adc[0];
    f->adc_ch1      = g_adc[1];
    f->adc_ch2      = g_adc[2];
    f->adc_ch3      = g_adc[3];
    f->status       = (uint8_t)((g_dht_ok   ? 0x01 : 0x00) |
                                (g_accel_ok ? 0x02 : 0x00) |
                                (g_adc_ok   ? 0x04 : 0x00));
    f->reserved     = 0x00;
    f->crc          = flash_frame_crc(f);
}

// ── OLED update ────────────────────────────────────────────────────────────
static void oled_update(void) {
    // Row 1 — date + RTC temp
    oled_clear_row(1);
    oled_printf(0, 1, "%04u-%02u-%02u  %4.1fC",
                2000 + g_time.year, g_time.month, g_time.date,
                g_rtc_temp);

    // Row 2 — time + DHT11
    oled_clear_row(2);
    if (g_dht_ok)
        oled_printf(0, 2, "%02u:%02u:%02u T:%uC H:%u%%",
                    g_time.hours, g_time.minutes, g_time.seconds,
                    g_dht.temp_int, g_dht.hum_int);
    else
        oled_printf(0, 2, "%02u:%02u:%02u DHT:err",
                    g_time.hours, g_time.minutes, g_time.seconds);

    // Row 3 — ADXL raw
    oled_clear_row(3);
    if (g_accel_ok)
        oled_printf(0, 3, "X:%4d Y:%4d Z:%4d",
                    g_accel.x, g_accel.y, g_accel.z);
    else
        oled_str(0, 3, "ADXL345: no data");

    // Row 4 — acceleration g
    oled_clear_row(4);
    oled_printf(0, 4, "Ax:%5.2f Ay:%5.2f",
                adxl345_to_g(g_accel.x), adxl345_to_g(g_accel.y));

    // Row 5 — ADS1115 ch0 ch1
    oled_clear_row(5);
    if (g_adc_ok)
        oled_printf(0, 5, "A0:%.0f A1:%.0f mV",
                    ads1115_to_mv(g_adc[0]), ads1115_to_mv(g_adc[1]));
    else
        oled_str(0, 5, "ADS1115: err");

    // Row 6 — ADS1115 ch2 ch3
    oled_clear_row(6);
    if (g_adc_ok)
        oled_printf(0, 6, "A2:%.0f A3:%.0f mV",
                    ads1115_to_mv(g_adc[2]), ads1115_to_mv(g_adc[3]));

    // Row 7 — frame + flash status
    oled_clear_row(7);
    if (g_flash_ok) {
        uint32_t stored = w25qxx_frame_count();
        uint32_t maxf   = w25qxx_max_frames();
        if (stored >= maxf)
            oled_printf(0, 7, "F:%lu FLASH FULL", (unsigned long)g_frame_num);
        else
            oled_printf(0, 7, "F:%lu %lu/%lu",
                        (unsigned long)g_frame_num,
                        (unsigned long)stored,
                        (unsigned long)maxf);
    } else {
        oled_printf(0, 7, "F:%lu FLASH:FAIL",
                    (unsigned long)g_frame_num);
    }

    oled_show();
}

// ── USB serial print ───────────────────────────────────────────────────────
static void usb_print_frame(void) {
    char ts[20];
    ds3231_format(&g_time, ts);
    printf("%s | T:%uC H:%u%% | X:%d Y:%d Z:%d | "
           "Ax:%.2fg Ay:%.2fg Az:%.2fg | RTC:%.2fC | "
           "A0:%.1f A1:%.1f A2:%.1f A3:%.1f mV | "
           "Flash:%lu/%lu | F:%lu\n",
           ts,
           g_dht.temp_int, g_dht.hum_int,
           g_accel.x, g_accel.y, g_accel.z,
           adxl345_to_g(g_accel.x),
           adxl345_to_g(g_accel.y),
           adxl345_to_g(g_accel.z),
           g_rtc_temp,
           ads1115_to_mv(g_adc[0]),
           ads1115_to_mv(g_adc[1]),
           ads1115_to_mv(g_adc[2]),
           ads1115_to_mv(g_adc[3]),
           (unsigned long)w25qxx_frame_count(),
           (unsigned long)w25qxx_max_frames(),
           (unsigned long)g_frame_num);
}

// ── Non-blocking USB command processor ────────────────────────────────────
static void poll_usb(void) {
    int c;
    while ((c = getchar_timeout_us(0)) != PICO_ERROR_TIMEOUT) {
        char ch = (char)c;
        if (ch == '\r' || ch == '\n') {
            if (cmd_pos == 0) continue;
            cmd_buf[cmd_pos] = '\0';
            cmd_pos = 0;

            // SET ──────────────────────────────────────────────
            if (strncmp(cmd_buf, "SET ", 4) == 0) {
                if (ds3231_parse_set_cmd(cmd_buf)) {
                    ds3231_read_time(&g_time);
                    char ts[20]; ds3231_format(&g_time, ts);
                    printf("RTC set OK: %s\n", ts);
                } else {
                    printf("Usage: SET YYYY-MM-DD HH:MM:SS\n");
                }

            // DUMP ─────────────────────────────────────────────
            } else if (strcmp(cmd_buf, "DUMP") == 0) {
                if (!g_flash_ok) {
                    printf("ERROR: Flash not available\n");
                } else if (w25qxx_frame_count() == 0) {
                    printf("Flash is empty — no frames to dump\n");
                } else {
                    oled_clear_row(7);
                    oled_str(0, 7, "Dumping flash...");
                    oled_show();
                    w25qxx_dump_csv();
                    oled_clear_row(7);
                    oled_str(0, 7, "Dump complete");
                    oled_show();
                }

            // ERASE ────────────────────────────────────────────
            } else if (strcmp(cmd_buf, "ERASE") == 0) {
                if (!g_flash_ok) {
                    printf("ERROR: Flash not available\n");
                } else {
                    printf("Erasing W25Qxx (chip erase — may take up to 30 s)...\n");
                    oled_clear_row(7);
                    oled_str(0, 7, "Erasing flash..");
                    oled_show();
                    if (w25qxx_erase_all()) {
                        oled_str(0, 7, "Erase done");
                    } else {
                        printf("Erase FAILED\n");
                        oled_str(0, 7, "ERASE FAILED!");
                    }
                    oled_show();
                }

            // STATUS ───────────────────────────────────────────
            } else if (strcmp(cmd_buf, "STATUS") == 0) {
                char ts[20]; ds3231_format(&g_time, ts);
                uint8_t devid = 0; adxl345_read_devid(&devid);
                printf("--- STATUS ---\n");
                printf("RTC time   : %s\n", ts);
                printf("RTC temp   : %.2f C\n", g_rtc_temp);
                printf("DHT11      : %s T=%uC H=%u%%\n",
                       g_dht_ok ? "OK" : "FAIL",
                       g_dht.temp_int, g_dht.hum_int);
                printf("ADXL345 ID : 0x%02X %s\n", devid,
                       devid == 0xE5 ? "(OK)" : "(FAIL-tie SDO to GND)");
                printf("Accel      : X=%d Y=%d Z=%d\n",
                       g_accel.x, g_accel.y, g_accel.z);
                printf("ADS1115    : %s\n", g_adc_ok ? "OK" : "FAIL");
                printf("  CH0=%.2f CH1=%.2f CH2=%.2f CH3=%.2f mV\n",
                       ads1115_to_mv(g_adc[0]), ads1115_to_mv(g_adc[1]),
                       ads1115_to_mv(g_adc[2]), ads1115_to_mv(g_adc[3]));
                printf("W25Qxx     : %s  %lu KB  %lu/%lu frames\n",
                       g_flash_ok ? "OK" : "FAIL",
                       (unsigned long)(w25qxx_capacity() / 1024),
                       (unsigned long)w25qxx_frame_count(),
                       (unsigned long)w25qxx_max_frames());
                printf("Frame num  : %lu\n", (unsigned long)g_frame_num);
                printf("--------------\n");

            // READ N ───────────────────────────────────────────
            } else if (strncmp(cmd_buf, "READ ", 5) == 0) {
                if (!g_flash_ok) {
                    printf("ERROR: Flash not available\n");
                } else {
                    uint32_t idx = (uint32_t)atoi(cmd_buf + 5);
                    if (idx >= w25qxx_frame_count()) {
                        printf("ERROR: frame %lu out of range (0-%lu)\n",
                               (unsigned long)idx,
                               (unsigned long)w25qxx_frame_count() - 1);
                    } else {
                        flash_frame_t f;
                        if (w25qxx_read_frame(idx, &f)) {
                            ds3231_time_t t;
                            ds3231_from_unix(f.unix_ts, &t);
                            char fts[20]; ds3231_format(&t, fts);
                            printf("Frame %lu: %s | "
                                   "T:%uC H:%u%% | X:%d Y:%d Z:%d | "
                                   "A0:%.2f A1:%.2f A2:%.2f A3:%.2f mV | "
                                   "RTC:%.2fC | CRC:0x%04X\n",
                                   (unsigned long)idx, fts,
                                   f.temp_c, f.hum_rh,
                                   f.accel_x, f.accel_y, f.accel_z,
                                   ads1115_to_mv(f.adc_ch0),
                                   ads1115_to_mv(f.adc_ch1),
                                   ads1115_to_mv(f.adc_ch2),
                                   ads1115_to_mv(f.adc_ch3),
                                   (float)f.rtc_temp_raw / 100.0f,
                                   f.crc);
                        }
                    }
                }

            } else {
                printf("Commands: SET | DUMP | ERASE | STATUS | READ N\n");
            }

        } else if (cmd_pos < CMD_BUF - 1) {
            cmd_buf[cmd_pos++] = ch;
        }
    }
}

// ── Main ───────────────────────────────────────────────────────────────────
int main(void) {
    stdio_init_all();
    sleep_ms(5000);

    // ── I2C0 (DS3231 + ADS1115) ───────────────────────────────────────────
    i2c_init(I2C0_PORT, I2C0_FREQ_HZ);
    gpio_set_function(I2C0_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C0_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(I2C0_SDA);
    gpio_pull_up(I2C0_SCL);
    sleep_ms(5);

    // ── OLED first — shows boot progress ──────────────────────────────────
    // NOTE: ssd1306_init() calls spi_init(SPI1_PORT) internally.
    // w25qxx_init() will also call spi_init(SPI1_PORT) — that is safe
    // because the Pico SDK spi_init is idempotent on the same port
    // provided both use the same format (mode 0 — both do).
    oled_init();
    oled_clear();
    oled_str(2, 0, "  DAQ  PICO2  ");
    oled_str(1, 3, "  Booting...  ");
    oled_show();

    // ── DS3231 RTC ────────────────────────────────────────────────────────
    if (!ds3231_init()) {
        oled_clear();
        oled_str(0, 0, "  DAQ  PICO2  ");
        oled_str(0, 2, "DS3231 NOT FOUND");
        oled_str(0, 3, "GP4=SDA GP5=SCL");
        oled_show();
        printf("ERROR: DS3231 not found on I2C0\n");
        while (1) tight_loop_contents();
    }
    ds3231_read_time(&g_time);
    ds3231_read_temp(&g_rtc_temp);
    {
        char ts[20]; ds3231_format(&g_time, ts);
        printf("DS3231  OK : %s  %.2fC\n", ts, g_rtc_temp);
    }
    printf("Set time   : SET YYYY-MM-DD HH:MM:SS\n");

    // ── ADS1115 ───────────────────────────────────────────────────────────
    if (!ads1115_init()) {
        printf("WARNING: ADS1115 not found at 0x%02X — ADC data will be 0\n",
               ADS1115_ADDR);
        oled_str(0, 5, "ADS1115:FAIL");
        oled_show(); sleep_ms(1200);
    } else {
        printf("ADS1115 OK : 0x%02X  PGA=+/-4.096V\n", ADS1115_ADDR);
    }

    // ── W25Qxx Flash ──────────────────────────────────────────────────────
    g_flash_ok = w25qxx_init();
    if (!g_flash_ok) {
        printf("WARNING: W25Qxx not found — logging disabled\n");
        oled_str(0, 6, "W25Qxx:FAIL");
        oled_show(); sleep_ms(1200);
    }

    // ── ADXL345 ───────────────────────────────────────────────────────────
    adxl345_init();
    {
        uint8_t devid = 0;
        adxl345_read_devid(&devid);
        if (devid == 0xE5)
            printf("ADXL345 OK : 0x%02X\n", devid);
        else {
            printf("ADXL345    : 0x%02X FAIL — tie SDO to GND!\n", devid);
            oled_str(0, 4, "ADXL:FAIL SDO?");
            oled_show(); sleep_ms(1200);
        }
    }

    // ── DHT11 ─────────────────────────────────────────────────────────────
    dht11_init();
    printf("DHT11   OK : GP%d\n", DHT11_PIN);

    // ── Fixed title row ───────────────────────────────────────────────────
    oled_clear();
    oled_str(2, 0, "  DAQ  PICO2  ");
    oled_show();

    printf("---------- Acquisition started ----------\n");
    printf("datetime | T Hum | ax ay az | ax_g ay_g az_g | "
           "A0 A1 A2 A3 mV | RTC | Flash | Frame\n");
    printf("-----------------------------------------\n");

    uint8_t rtc_temp_ctr = 0;

    // ── Acquisition loop ──────────────────────────────────────────────────
    while (true) {

        // 1. Non-blocking USB command poll
        poll_usb();

        // 2. DS3231 time
        ds3231_read_time(&g_time);

        // 3. DS3231 temperature — every N frames
        if (rtc_temp_ctr == 0)
            ds3231_read_temp(&g_rtc_temp);
        rtc_temp_ctr = (uint8_t)((rtc_temp_ctr + 1) % RTC_TEMP_READ_EVERY);

        // 4. DHT11 (~22 ms blocking)
        g_dht_ok = dht11_read(&g_dht);

        // 5. ADXL345 (fast SPI burst ~10 µs)
        g_accel_ok = adxl345_read(&g_accel);

        // 6. ADS1115 — 4 channels × ~9 ms = ~36 ms total
        g_adc_ok = true;
        for (uint8_t ch = 0; ch < 4; ch++) {
            if (!ads1115_read_channel(ch, &g_adc[ch]))
                g_adc_ok = false;
        }

        // 7. Build frame + write to W25Qxx flash
        if (g_flash_ok) {
            flash_frame_t f;
            build_frame(&f);
            if (!w25qxx_write_frame(&f)) {
                if (g_frame_num % 20 == 0)
                    printf("WARN: Flash full (frame %lu) — send ERASE\n",
                           (unsigned long)g_frame_num);
            }
        }

        // 8. USB serial print
        usb_print_frame();

        // 9. OLED update
        oled_update();

        g_frame_num++;

        // 10. Wait remainder of sample interval
        //  DHT11 ~22 ms + ADS1115 ~36 ms = ~58 ms acquisition time
        uint32_t elapsed = 58;
        if (SAMPLE_INTERVAL_MS > elapsed)
            sleep_ms(SAMPLE_INTERVAL_MS - elapsed);
    }
}