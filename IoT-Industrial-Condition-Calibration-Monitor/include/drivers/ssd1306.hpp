#pragma once
#include "drivers/i2c_bus.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace iccm {

// Minimal SSD1306 128x64 monochrome OLED driver (I2C address 0x3C).
// Supports a small 5x7 bitmap font sufficient for the ICCM status/alarm
// screens (uppercase letters, digits, and common punctuation).
class SSD1306 {
public:
    static constexpr int kWidth = 128;
    static constexpr int kHeight = 64;
    static constexpr int kPages = kHeight / 8; // 8 rows of pixels per page

    explicit SSD1306(I2CBus& bus, uint8_t addr = 0x3C);

    bool init();

    void clear();
    // Draws text at character-cell (col, row); each cell is 6x8 px, so the
    // display is 21 columns x 8 rows of text.
    void draw_text(int col, int row, const std::string& text);
    bool update(); // pushes the framebuffer to the display over I2C

    bool is_initialized() const { return initialized_; }

private:
    bool write_command(uint8_t cmd);
    bool write_commands(const std::vector<uint8_t>& cmds);

    I2CBus& bus_;
    uint8_t addr_;
    bool initialized_{false};

    // Page-major framebuffer: kPages * kWidth bytes, each byte = 8 vertical px.
    std::vector<uint8_t> framebuffer_;
};

} // namespace iccm
