// frame.c — CRC-16/CCITT for flash_frame_t

#include "frame.h"

uint16_t flash_frame_crc(const flash_frame_t *f) {
    const uint8_t *data = (const uint8_t *)f;
    uint16_t len = (uint16_t)(sizeof(flash_frame_t) - sizeof(uint16_t));
    uint16_t crc = 0xFFFF;
    for (uint16_t i = 0; i < len; i++) {
        crc ^= (uint16_t)data[i] << 8;
        for (int b = 0; b < 8; b++)
            crc = (crc & 0x8000)
                  ? (uint16_t)((crc << 1) ^ 0x1021)
                  : (uint16_t)(crc << 1);
    }
    return crc;
}