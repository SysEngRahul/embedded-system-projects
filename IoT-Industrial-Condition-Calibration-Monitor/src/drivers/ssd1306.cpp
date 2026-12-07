#include "drivers/ssd1306.hpp"
#include "common/logger.hpp"
#include <cstring>
#include <unordered_map>

namespace {
constexpr const char* kTag = "SSD1306";

// SSD1306 control bytes: 0x00 prefix = command stream, 0x40 prefix = data stream.
constexpr uint8_t CTRL_CMD  = 0x00;
constexpr uint8_t CTRL_DATA = 0x40;

// 5x7 font, 5 columns per glyph, bit0 = top pixel. Covers the limited
// character set used by ICCM's status/alarm screens.
struct Glyph { uint8_t cols[5]; };

const std::unordered_map<char, Glyph>& font_table() {
    static const std::unordered_map<char, Glyph> table = {
        {' ', {{0x00,0x00,0x00,0x00,0x00}}},
        {'!', {{0x00,0x00,0x5F,0x00,0x00}}},
        {'%', {{0x23,0x13,0x08,0x64,0x62}}},
        {'.', {{0x00,0x60,0x60,0x00,0x00}}},
        {'-', {{0x08,0x08,0x08,0x08,0x08}}},
        {'/', {{0x20,0x10,0x08,0x04,0x02}}},
        {':', {{0x00,0x36,0x36,0x00,0x00}}},
        {'0', {{0x3E,0x51,0x49,0x45,0x3E}}},
        {'1', {{0x00,0x42,0x7F,0x40,0x00}}},
        {'2', {{0x42,0x61,0x51,0x49,0x46}}},
        {'3', {{0x21,0x41,0x45,0x4B,0x31}}},
        {'4', {{0x18,0x14,0x12,0x7F,0x10}}},
        {'5', {{0x27,0x45,0x45,0x45,0x39}}},
        {'6', {{0x3C,0x4A,0x49,0x49,0x30}}},
        {'7', {{0x01,0x71,0x09,0x05,0x03}}},
        {'8', {{0x36,0x49,0x49,0x49,0x36}}},
        {'9', {{0x06,0x49,0x49,0x29,0x1E}}},
        {'A', {{0x7E,0x11,0x11,0x11,0x7E}}},
        {'B', {{0x7F,0x49,0x49,0x49,0x36}}},
        {'C', {{0x3E,0x41,0x41,0x41,0x22}}},
        {'D', {{0x7F,0x41,0x41,0x22,0x1C}}},
        {'E', {{0x7F,0x49,0x49,0x49,0x41}}},
        {'F', {{0x7F,0x09,0x09,0x09,0x01}}},
        {'G', {{0x3E,0x41,0x49,0x49,0x7A}}},
        {'H', {{0x7F,0x08,0x08,0x08,0x7F}}},
        {'I', {{0x00,0x41,0x7F,0x41,0x00}}},
        {'J', {{0x20,0x40,0x41,0x3F,0x01}}},
        {'K', {{0x7F,0x08,0x14,0x22,0x41}}},
        {'L', {{0x7F,0x40,0x40,0x40,0x40}}},
        {'M', {{0x7F,0x02,0x0C,0x02,0x7F}}},
        {'N', {{0x7F,0x04,0x08,0x10,0x7F}}},
        {'O', {{0x3E,0x41,0x41,0x41,0x3E}}},
        {'P', {{0x7F,0x09,0x09,0x09,0x06}}},
        {'Q', {{0x3E,0x41,0x51,0x21,0x5E}}},
        {'R', {{0x7F,0x09,0x19,0x29,0x46}}},
        {'S', {{0x46,0x49,0x49,0x49,0x31}}},
        {'T', {{0x01,0x01,0x7F,0x01,0x01}}},
        {'U', {{0x3F,0x40,0x40,0x40,0x3F}}},
        {'V', {{0x1F,0x20,0x40,0x20,0x1F}}},
        {'W', {{0x3F,0x40,0x38,0x40,0x3F}}},
        {'X', {{0x63,0x14,0x08,0x14,0x63}}},
        {'Y', {{0x07,0x08,0x70,0x08,0x07}}},
        {'Z', {{0x61,0x51,0x49,0x45,0x43}}},
    };
    return table;
}
}

namespace iccm {

SSD1306::SSD1306(I2CBus& bus, uint8_t addr)
    : bus_(bus), addr_(addr), framebuffer_(kPages * kWidth, 0x00) {}

bool SSD1306::write_command(uint8_t cmd) {
    uint8_t buf[2] = { CTRL_CMD, cmd };
    return bus_.write_raw(addr_, buf, sizeof(buf));
}

bool SSD1306::write_commands(const std::vector<uint8_t>& cmds) {
    for (uint8_t c : cmds) {
        if (!write_command(c)) return false;
    }
    return true;
}

bool SSD1306::init() {
    // Standard SSD1306 128x64 init sequence (charge pump enabled, no external Vcc).
    const std::vector<uint8_t> seq = {
        0xAE,       // display off
        0xD5, 0x80, // clock divide ratio / osc freq
        0xA8, 0x3F, // multiplex ratio = 64-1
        0xD3, 0x00, // display offset = 0
        0x40,       // display start line = 0
        0x8D, 0x14, // charge pump enable
        0x20, 0x00, // memory addressing mode = horizontal
        0xA1,       // segment remap
        0xC8,       // COM output scan direction remapped
        0xDA, 0x12, // COM pins hardware config
        0x81, 0xCF, // contrast
        0xD9, 0xF1, // pre-charge period
        0xDB, 0x40, // VCOMH deselect level
        0xA4,       // resume to RAM content display
        0xA6,       // normal (not inverted) display
        0xAF        // display on
    };
    if (!write_commands(seq)) {
        LOG_ERROR(kTag, "Init sequence failed (device not responding?)");
        initialized_ = false;
        return false;
    }
    initialized_ = true;
    clear();
    LOG_INFO(kTag, "Initialized 128x64");
    return true;
}

void SSD1306::clear() {
    std::fill(framebuffer_.begin(), framebuffer_.end(), 0x00);
}

void SSD1306::draw_text(int col, int row, const std::string& text) {
    if (row < 0 || row >= kPages) return;
    const auto& fonts = font_table();
    int cx = col;
    for (char c : text) {
        if (cx < 0 || cx * 6 + 5 >= kWidth) { ++cx; continue; }
        char up = (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
        auto it = fonts.find(up);
        const Glyph& g = (it != fonts.end()) ? it->second : fonts.at(' ');
        int base = row * kWidth + cx * 6;
        for (int i = 0; i < 5; ++i) {
            framebuffer_[base + i] = g.cols[i];
        }
        framebuffer_[base + 5] = 0x00; // 1px column gap
        ++cx;
    }
}

bool SSD1306::update() {
    if (!initialized_) return false;

    // Full-frame addressing window: columns 0-127, pages 0-7.
    const std::vector<uint8_t> addr_cmds = {
        0x21, 0x00, 0x7F, // column address range
        0x22, 0x00, 0x07  // page address range
    };
    if (!write_commands(addr_cmds)) return false;

    // Send framebuffer in chunks prefixed with the data control byte.
    constexpr size_t kChunk = 16;
    std::vector<uint8_t> packet(kChunk + 1);
    packet[0] = CTRL_DATA;
    for (size_t offset = 0; offset < framebuffer_.size(); offset += kChunk) {
        size_t n = std::min(kChunk, framebuffer_.size() - offset);
        std::memcpy(&packet[1], &framebuffer_[offset], n);
        if (!bus_.write_raw(addr_, packet.data(), n + 1)) {
            LOG_ERROR(kTag, "Framebuffer push failed");
            return false;
        }
    }
    return true;
}

} // namespace iccm
