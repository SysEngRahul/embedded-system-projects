#pragma once
#include <cstdint>

namespace iccm {
namespace constants {

// I2C
constexpr const char* kDefaultI2cBusPath = "/dev/i2c-2"; // BBB I2C2 -> P9_19 (SCL), P9_20 (SDA)

constexpr uint8_t kAddrADXL345 = 0x53;
constexpr uint8_t kAddrADS1115 = 0x48;
constexpr uint8_t kAddrDS3231  = 0x68;
constexpr uint8_t kAddrSSD1306 = 0x3C;

// Default config file path
constexpr const char* kDefaultConfigPath = "config/iccm.conf";

// MQTT
constexpr const char* kDefaultMqttHost = "127.0.0.1";
constexpr int kDefaultMqttPort = 1883;
constexpr int kDefaultKeepaliveSec = 30;

// Local logging
constexpr const char* kDefaultLogCsvPath = "logs/iccm.csv";

// Sampling
constexpr int kDefaultSamplePeriodMs = 1000;

} // namespace constants
} // namespace iccm
