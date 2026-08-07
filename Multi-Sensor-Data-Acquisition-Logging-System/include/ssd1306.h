// ssd1306.h — SSD1306 128x64 OLED driver (7-pin SPI1)
// Pinout: GND VCC D0(SCK/GP10) D1(MOSI/GP11) RES(GP15) DC(GP14) CS(GP13)

#ifndef SSD1306_H
#define SSD1306_H

#include <stdint.h>
#include <stdbool.h>

// Initialise SPI1, GPIO pins, and SSD1306 controller.
void oled_init(void);

// Clear framebuffer (all pixels off). Does NOT push to display.
void oled_clear(void);

// Clear a single 8-pixel-tall row (0-7).
void oled_clear_row(uint8_t row);

// Push framebuffer to display over SPI.
void oled_show(void);

// Draw a single ASCII character at character column (0-20), row (0-7).
void oled_char(uint8_t col, uint8_t row, char c);

// Draw a null-terminated string.
void oled_str(uint8_t col, uint8_t row, const char *s);

// Draw a formatted string (printf-style). Max 21 characters per call.
void oled_printf(uint8_t col, uint8_t row, const char *fmt, ...);

// Draw a filled horizontal bar (0-100%) on a row.
void oled_bar(uint8_t row, uint8_t pct);

#endif // SSD1306_H