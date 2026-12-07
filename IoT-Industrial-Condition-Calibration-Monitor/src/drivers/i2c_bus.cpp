#include "drivers/i2c_bus.hpp"
#include "common/logger.hpp"

#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <linux/i2c-dev.h>
#include <cstring>

namespace {
constexpr const char* kTag = "I2CBus";
}

namespace iccm {

I2CBus::~I2CBus() {
    close();
}

bool I2CBus::open(const std::string& device_path) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
    fd_ = ::open(device_path.c_str(), O_RDWR);
    if (fd_ < 0) {
        LOG_ERROR(kTag, "Failed to open " + device_path + ": " + std::strerror(errno));
        return false;
    }
    current_addr_ = 0xFF;
    LOG_INFO(kTag, "Opened I2C bus " + device_path);
    return true;
}

void I2CBus::close() {
    std::lock_guard<std::mutex> lock(mutex_);
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
}

bool I2CBus::select_slave(uint8_t addr7) {
    // Caller already holds mutex_.
    if (fd_ < 0) return false;
    if (current_addr_ == addr7) return true;
    if (ioctl(fd_, I2C_SLAVE, addr7) < 0) {
        LOG_ERROR(kTag, "ioctl(I2C_SLAVE) failed for 0x" + std::to_string(addr7));
        return false;
    }
    current_addr_ = addr7;
    return true;
}

bool I2CBus::write_reg8(uint8_t addr7, uint8_t reg, uint8_t value) {
    uint8_t buf[2] = {reg, value};
    std::lock_guard<std::mutex> lock(mutex_);
    if (!select_slave(addr7)) return false;
    ssize_t n = ::write(fd_, buf, sizeof(buf));
    if (n != static_cast<ssize_t>(sizeof(buf))) {
        LOG_ERROR(kTag, "write_reg8 failed (addr=0x" + std::to_string(addr7) +
                            " reg=0x" + std::to_string(reg) + ")");
        return false;
    }
    return true;
}

bool I2CBus::read_reg8(uint8_t addr7, uint8_t reg, uint8_t& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!select_slave(addr7)) return false;
    if (::write(fd_, &reg, 1) != 1) {
        LOG_ERROR(kTag, "read_reg8: register select write failed");
        return false;
    }
    if (::read(fd_, &value, 1) != 1) {
        LOG_ERROR(kTag, "read_reg8: read failed");
        return false;
    }
    return true;
}

bool I2CBus::read_bytes(uint8_t addr7, uint8_t reg, uint8_t* buf, size_t len) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!select_slave(addr7)) return false;
    if (::write(fd_, &reg, 1) != 1) {
        LOG_ERROR(kTag, "read_bytes: register select write failed");
        return false;
    }
    ssize_t n = ::read(fd_, buf, len);
    if (n != static_cast<ssize_t>(len)) {
        LOG_ERROR(kTag, "read_bytes: short read");
        return false;
    }
    return true;
}

bool I2CBus::write_bytes(uint8_t addr7, uint8_t reg, const uint8_t* buf, size_t len) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!select_slave(addr7)) return false;

    std::string tmp;
    tmp.resize(len + 1);
    tmp[0] = static_cast<char>(reg);
    std::memcpy(&tmp[1], buf, len);

    ssize_t n = ::write(fd_, tmp.data(), tmp.size());
    if (n != static_cast<ssize_t>(tmp.size())) {
        LOG_ERROR(kTag, "write_bytes failed");
        return false;
    }
    return true;
}

bool I2CBus::write_raw(uint8_t addr7, const uint8_t* buf, size_t len) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!select_slave(addr7)) return false;
    ssize_t n = ::write(fd_, buf, len);
    if (n != static_cast<ssize_t>(len)) {
        LOG_ERROR(kTag, "write_raw failed");
        return false;
    }
    return true;
}

} // namespace iccm
