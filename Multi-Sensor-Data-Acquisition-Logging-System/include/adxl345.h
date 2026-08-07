// adxl345.h
#ifndef ADXL345_H
#define ADXL345_H
#include <stdint.h>
#include <stdbool.h>
typedef struct { int16_t x, y, z; } adxl345_data_t;
void adxl345_init(void);
bool adxl345_read(adxl345_data_t *out);
bool adxl345_read_devid(uint8_t *devid);

// Convert raw count to g (±4g range, 10-bit full-res: 128 counts/g)
static inline float adxl345_to_g(int16_t raw) { return raw / 128.0f; }
#endif