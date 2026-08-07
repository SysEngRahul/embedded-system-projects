

#include <stdio.h>
#include <string.h>
#include <math.h>
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"
#include "max30100.h"
#include "heart_rate.h"
#include "hardware/i2c.h"
#include "hardware/spi.h"

#define I2C_PORT i2c0
#define I2C_SDA 4
#define I2C_SCL 5
#define SPI_PORT spi0
#define PIN_SCK 18
#define PIN_TX 19
#define PIN_CS 17
#define PIN_DC 20
#define PIN_RES 21

#define MAX_ADDR 0x57
#define RTC_ADDR 0x68
#define OLED_W 128
#define OLED_PAGES 8

// ═══════════════════════════════════════════
//  SET YOUR TIME HERE before flashing
// ═══════════════════════════════════════════
#define SET_HOUR   15
#define SET_MIN    18
#define SET_SEC    00
#define SET_DATE   13
#define SET_MONTH  04
#define SET_YEAR   25   // last 2 digits of year
#define SET_DOW    1    // 1=Sun, 2=Mon, 3=Tue, 4=Wed, 5=Thu, 6=Fri, 7=Sat
// ═══════════════════════════════════════════

// -- Processing Variables --
#define ALPHA 0.95f
#define BPM_BUF 8
#define SPO2_BUF 100

static float g_ir_dc=0, g_bpm=0, g_spo2=0;
static float ir_buf[SPO2_BUF];
static int sp_idx=0;
static bool sp_full=false;
static float bpm_buffer[BPM_BUF];
static int bpm_ptr=0, bpm_cnt=0;
static bool beat_init=false;
static uint8_t fb[OLED_PAGES][OLED_W];

static const uint8_t F[][5] = {
    {0x3E,0x51,0x49,0x45,0x3E}, // 0
    {0x00,0x42,0x7F,0x40,0x00}, // 1
    {0x42,0x61,0x51,0x49,0x46}, // 2
    {0x21,0x41,0x45,0x4B,0x31}, // 3
    {0x18,0x14,0x12,0x7F,0x10}, // 4
    {0x27,0x45,0x45,0x45,0x39}, // 5
    {0x3C,0x4A,0x49,0x49,0x30}, // 6
    {0x01,0x71,0x09,0x05,0x03}, // 7
    {0x36,0x49,0x49,0x49,0x36}, // 8
    {0x06,0x49,0x49,0x29,0x1E}, // 9
    {0x00,0x36,0x36,0x00,0x00}, // : (10)
    {0x00,0x00,0x00,0x00,0x00}, // space (11)
    {0x20,0x10,0x08,0x04,0x02}, // / (12)
    {0x7F,0x49,0x49,0x49,0x31}, // B (13)
    {0x7F,0x09,0x09,0x09,0x06}, // P (14)
    {0x7F,0x08,0x08,0x08,0x7F}, // M (15)
    {0x3E,0x41,0x49,0x49,0x7A}, // S (16)
    {0x3E,0x41,0x41,0x41,0x3E}, // O (17)
    {0x31,0x4A,0x4C,0x48,0x30}, // % (18)
    {0x7F,0x09,0x19,0x29,0x46}, // R (19)
    {0x7F,0x40,0x40,0x40,0x7F}, // U (20)
    {0x3F,0x40,0x40,0x40,0x3F}, // C (21)
    {0x7F,0x40,0x40,0x40,0x40}, // L (22)
    {0x7E,0x11,0x11,0x11,0x7E}, // D (23)
    {0x7F,0x49,0x49,0x49,0x36}, // E (24)
};

static void mx_wr(uint8_t r, uint8_t v) { uint8_t b[2]={r,v}; i2c_write_blocking(I2C_PORT,MAX_ADDR,b,2,false); }
static uint8_t mx_rd(uint8_t r) { uint8_t v; i2c_write_blocking(I2C_PORT,MAX_ADDR,&r,1,true); i2c_read_blocking(I2C_PORT,MAX_ADDR,&v,1,false); return v; }

// Convert decimal to BCD
static uint8_t d2b(uint8_t d) { return ((d/10)<<4)|(d%10); }
// Convert BCD to decimal
static uint8_t b2d(uint8_t b) { return (b>>4)*10+(b&0xF); }

static void oled_cmd(uint8_t c) { gpio_put(PIN_CS,0); gpio_put(PIN_DC,0); spi_write_blocking(SPI_PORT,&c,1); gpio_put(PIN_CS,1); }
static void oled_data(uint8_t *d, size_t n) { gpio_put(PIN_CS,0); gpio_put(PIN_DC,1); spi_write_blocking(SPI_PORT,d,n); gpio_put(PIN_CS,1); }

static void oled_init() {
    gpio_put(PIN_RES,0); sleep_ms(50); gpio_put(PIN_RES,1); sleep_ms(50);
    uint8_t cmds[]={0xAE,0xD5,0x80,0xA8,0x3F,0xD3,0x00,0x40,0x8D,0x14,0x20,0x02,0xA1,0xC8,0xDA,0x12,0x81,0xCF,0xD9,0xF1,0xDB,0x40,0xA4,0xA6,0xAF};
    for(int i=0; i<sizeof(cmds); i++) oled_cmd(cmds[i]);
}

// ─────────────────────────────────────────
//  DS3231 Functions
// ─────────────────────────────────────────

static void rtc_init() {
    // Clear EOSC bit in control register (0x0E) to keep oscillator running on battery
    uint8_t reg = 0x0E, ctrl;
    i2c_write_blocking(I2C_PORT, RTC_ADDR, &reg, 1, true);
    i2c_read_blocking(I2C_PORT, RTC_ADDR, &ctrl, 1, false);
    ctrl &= 0x1F;
    uint8_t buf[2] = {0x0E, ctrl};
    i2c_write_blocking(I2C_PORT, RTC_ADDR, buf, 2, false);

    // Clear OSF (Oscillator Stop Flag) in status register (0x0F)
    reg = 0x0F; uint8_t status;
    i2c_write_blocking(I2C_PORT, RTC_ADDR, &reg, 1, true);
    i2c_read_blocking(I2C_PORT, RTC_ADDR, &status, 1, false);
    status &= 0x7F;
    uint8_t sbuf[2] = {0x0F, status};
    i2c_write_blocking(I2C_PORT, RTC_ADDR, sbuf, 2, false);
}

static bool rtc_needs_set() {
    // Check OSF (bit 7 of status register 0x0F)
    // If OSF=1, oscillator was stopped at some point — time is unreliable
    uint8_t reg = 0x0F, status;
    i2c_write_blocking(I2C_PORT, RTC_ADDR, &reg, 1, true);
    i2c_read_blocking(I2C_PORT, RTC_ADDR, &status, 1, false);
    return (status & 0x80) != 0;
}

static void rtc_set_time(uint8_t hour, uint8_t min, uint8_t sec,
                          uint8_t date, uint8_t month, uint8_t year,
                          uint8_t dow) {
    // DS3231 registers 0x00–0x06:
    // sec, min, hour, dow, date, month, year  — all in BCD
    uint8_t buf[8] = {
        0x00,          // start register address
        d2b(sec),
        d2b(min),
        d2b(hour),     // 24-hour format, bit6=0
        d2b(dow),      // 1–7
        d2b(date),
        d2b(month),    // century bit left 0
        d2b(year)      // 2-digit year
    };
    i2c_write_blocking(I2C_PORT, RTC_ADDR, buf, 8, false);

    // Clear OSF flag after setting time
    uint8_t reg = 0x0F, status;
    i2c_write_blocking(I2C_PORT, RTC_ADDR, &reg, 1, true);
    i2c_read_blocking(I2C_PORT, RTC_ADDR, &status, 1, false);
    status &= 0x7F;
    uint8_t sbuf[2] = {0x0F, status};
    i2c_write_blocking(I2C_PORT, RTC_ADDR, sbuf, 2, false);
}

// ─────────────────────────────────────────

static void draw_str(int x, int p, const char *s) {
    while(*s) {
        uint8_t idx = 11;
        if     (*s >= '0' && *s <= '9') idx = *s - '0';
        else if(*s == ':')  idx = 10;
        else if(*s == '/')  idx = 12;
        else if(*s == 'B')  idx = 13;
        else if(*s == 'P')  idx = 14;
        else if(*s == 'M')  idx = 15;
        else if(*s == 'S')  idx = 16;
        else if(*s == 'O')  idx = 17;
        else if(*s == '%')  idx = 18;
        else if(*s == 'R')  idx = 19;
        else if(*s == 'U')  idx = 20;
        else if(*s == 'C')  idx = 21;
        else if(*s == 'L')  idx = 22;
        else if(*s == 'D')  idx = 23;
        else if(*s == 'E')  idx = 24;
        for(int j=0; j<5; j++) if(x+j < OLED_W) fb[p][x+j] = F[idx][j];
        x += 6; s++;
    }
}

static void process(uint16_t raw_ir) {
    g_ir_dc = ALPHA * g_ir_dc + (1.0f - ALPHA) * (float)raw_ir;
    float ac_ir = (float)raw_ir - g_ir_dc;
    ir_buf[sp_idx] = ac_ir;
    sp_idx = (sp_idx + 1) % SPO2_BUF;
    if (sp_idx == 0) sp_full = true;

    static float p1=0, p2=0;
    static uint32_t last_beat_ms = 0;
    uint32_t now_ms = to_ms_since_boot(get_absolute_time());

    if (p1 > p2 && p1 > ac_ir && p1 > 50.0f) {
        if (now_ms - last_beat_ms > 550) {
            if (beat_init) {
                float instant_bpm = 60000.0f / (float)(now_ms - last_beat_ms);
                if (instant_bpm > 45 && instant_bpm < 135) {
                    bpm_buffer[bpm_ptr++ % BPM_BUF] = instant_bpm;
                    if (bpm_cnt < BPM_BUF) bpm_cnt++;
                    float sum=0; for(int i=0; i<bpm_cnt; i++) sum += bpm_buffer[i];
                    g_bpm = sum/bpm_cnt;
                    if (sp_full) {
                        float ir_rms=0;
                        for(int i=0; i<SPO2_BUF; i++) ir_rms += ir_buf[i]*ir_buf[i];
                        g_spo2 = 110.0f - 18.0f * ((sqrtf(ir_rms)/g_ir_dc)*10.0f);
                        if (g_spo2 > 100) g_spo2 = 100;
                    }
                }
            }
            last_beat_ms = now_ms;
            beat_init = true;
        }
    }
    p2 = p1; p1 = ac_ir;
}

int main() {
    stdio_init_all();
    i2c_init(I2C_PORT, 400000);
    gpio_set_function(I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(I2C_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(I2C_SDA); gpio_pull_up(I2C_SCL);

    spi_init(SPI_PORT, 8000000);
    gpio_set_function(PIN_SCK, GPIO_FUNC_SPI);
    gpio_set_function(PIN_TX, GPIO_FUNC_SPI);
    gpio_init(PIN_CS); gpio_set_dir(PIN_CS, GPIO_OUT);
    gpio_init(PIN_DC); gpio_set_dir(PIN_DC, GPIO_OUT);
    gpio_init(PIN_RES); gpio_set_dir(PIN_RES, GPIO_OUT);

    oled_init();
    rtc_init();

    // ── Set time only if DS3231 lost power or was never set ──
   if (rtc_needs_set()) {
        rtc_set_time(SET_HOUR, SET_MIN, SET_SEC,
                     SET_DATE, SET_MONTH, SET_YEAR, SET_DOW);
    }

   /* rtc_set_time(SET_HOUR, SET_MIN, SET_SEC,
             SET_DATE, SET_MONTH, SET_YEAR, SET_DOW);*/

    mx_wr(0x06, 0x40); sleep_ms(100);
    mx_wr(0x09, 0xFF); mx_wr(0x07, 0x47); mx_wr(0x06, 0x03);

    while(1) {
        // -- Read MAX30100 --
        uint8_t wr = mx_rd(0x02), rd_ptr = mx_rd(0x04);
        int avail = (wr - rd_ptr + 16) % 16;
        for(int i=0; i<avail; i++) {
            uint8_t reg=0x05, d[4];
            i2c_write_blocking(I2C_PORT, MAX_ADDR, &reg, 1, true);
            i2c_read_blocking(I2C_PORT, MAX_ADDR, d, 4, false);
            uint16_t ir = (d[0]<<8)|d[1];
            if (ir > 6000) process(ir);
            else { g_bpm=0; g_spo2=0; beat_init=false; bpm_cnt=0; bpm_ptr=0; }
        }

        // -- Read DS3231 --
        uint8_t r = 0x00, dt[7];
        i2c_write_blocking(I2C_PORT, RTC_ADDR, &r, 1, true);
        i2c_read_blocking(I2C_PORT, RTC_ADDR, dt, 7, false);

        uint8_t sec   = b2d(dt[0] & 0x7F);
        uint8_t min   = b2d(dt[1] & 0x7F);
        uint8_t hour  = b2d(dt[2] & 0x3F);
        // dt[3] = day-of-week, skip
        uint8_t date  = b2d(dt[4] & 0x3F);
        uint8_t month = b2d(dt[5] & 0x1F);
        uint8_t year  = b2d(dt[6]);

        // -- Build display --
        memset(fb, 0, sizeof(fb));
        char time_str[12], date_str[12], bpm_str[12], spo2_str[12];

        sprintf(time_str, "%02d:%02d:%02d", hour, min, sec);
        sprintf(date_str, "%02d/%02d/20%02d", date, month, year);

        draw_str(24, 0, time_str); // Page 0: HH:MM:SS
        draw_str(14, 1, date_str); // Page 1: DD/MM/YYYY

        if(g_bpm > 10) {
            sprintf(bpm_str,  "BPM: %d",    (int)g_bpm);
            sprintf(spo2_str, "SPO2: %d%%", (int)g_spo2);
            draw_str(20, 4, bpm_str);
            draw_str(20, 6, spo2_str);
            printf("DATA >> %s %s | BPM: %d | SpO2: %d%%\n",
                   date_str, time_str, (int)g_bpm, (int)g_spo2);
        } else {
            draw_str(32, 5, "PLACE"); // only P,L,A... wait — use supported chars
            // Supported: B P M S O R U C L D E 0-9 : / %
            // "CURL PORE" won't help — just leave blank or show "---"
            draw_str(52, 5, "---"); // shown as spaces since '-' isn't in font
        }

        for(int p=0; p<8; p++) {
            oled_cmd(0xB0|p); oled_cmd(0x00); oled_cmd(0x10);
            oled_data(fb[p], 128);
        }
        sleep_ms(100);
    }
}
