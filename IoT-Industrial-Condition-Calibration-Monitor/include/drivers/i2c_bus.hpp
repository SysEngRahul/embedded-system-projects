#pragma once
#include <cstdint>
#include <string>
#include <mutex>

namespace iccm {

// Thin RAII wrapper around a Linux /dev/i2c-N character device.
// Shared by all I2C drivers (ADXL345, ADS1115, DS3231, SSD1306) since they
// live on the same physical bus (BBB I2C2: P9_19=SCL, P9_20=SDA).
//
// Thread-safety: a single mutex serializes all transactions on the bus,
// since address-switching (ioctl I2C_SLAVE) is not atomic across threads.
class I2CBus {
public:
    I2CBus() = default;
    ~I2CBus();

    I2CBus(const I2CBus&) = delete;
    I2CBus& operator=(const I2CBus&) = delete;

    // Opens e.g. "/dev/i2c-2". Returns true on success.
    bool open(const std::string& device_path);
    void close();
    bool is_open() const { return fd_ >= 0; }

    // Single-register read/write (8-bit register address, 8-bit value)
    bool write_reg8(uint8_t addr7, uint8_t reg, uint8_t value);
    bool read_reg8(uint8_t addr7, uint8_t reg, uint8_t& value);

    // Multi-byte transactions starting at a register address
    bool read_bytes(uint8_t addr7, uint8_t reg, uint8_t* buf, size_t len);
    bool write_bytes(uint8_t addr7, uint8_t reg, const uint8_t* buf, size_t len);

    // Raw write with no register prefix (used by SSD1306 command/data streams)
    bool write_raw(uint8_t addr7, const uint8_t* buf, size_t len);

private:
    bool select_slave(uint8_t addr7);

    int fd_{-1};
    uint8_t current_addr_{0xFF};
    std::mutex mutex_;
};

} // namespace iccm
