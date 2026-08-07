// frame.h — Shared data frame definition (28 bytes packed)
// Used by w25qxx.c for storage and main.c for building frames.
// All sensor readings for one sample period fit in one frame.

#ifndef FRAME_H
#define FRAME_H

#include <stdint.h>

#pragma pack(push, 1)
typedef struct {
    uint32_t unix_ts;       // DS3231 Unix timestamp              (4 bytes)
    int16_t  accel_x;       // ADXL345 raw X  (÷128 = g)         (2 bytes)
    int16_t  accel_y;       // ADXL345 raw Y                     (2 bytes)
    int16_t  accel_z;       // ADXL345 raw Z                     (2 bytes)
    uint8_t  temp_c;        // DHT11 temperature °C              (1 byte)
    uint8_t  hum_rh;        // DHT11 humidity %RH                (1 byte)
    int16_t  rtc_temp_raw;  // DS3231 temp × 100 (e.g. 2875)     (2 bytes)
    int16_t  adc_ch0;       // ADS1115 channel 0 raw count       (2 bytes)
    int16_t  adc_ch1;       // ADS1115 channel 1 raw count       (2 bytes)
    int16_t  adc_ch2;       // ADS1115 channel 2 raw count       (2 bytes)
    int16_t  adc_ch3;       // ADS1115 channel 3 raw count       (2 bytes)
    uint8_t  status;        // bit0=dht_ok bit1=accel_ok bit2=adc_ok (1 byte)
    uint8_t  reserved;      // future use, write 0x00            (1 byte)
    uint16_t crc;           // CRC-16/CCITT over bytes 0–25      (2 bytes)
} flash_frame_t;            // total: 28 bytes
#pragma pack(pop)

// Compute CRC-16/CCITT over all frame bytes except the last 2 (crc field).
uint16_t flash_frame_crc(const flash_frame_t *f);

#endif // FRAME_H