// dht11.h
#ifndef DHT11_H
#define DHT11_H
#include <stdbool.h>
#include <stdint.h>
typedef struct { uint8_t temp_int, temp_dec, hum_int, hum_dec; } dht11_data_t;
void dht11_init(void);
bool dht11_read(dht11_data_t *out);
#endif