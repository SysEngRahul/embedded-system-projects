#ifndef HEART_RATE_H
#define HEART_RATE_H

#include <stdint.h>
#include <stdbool.h>

#define BPM_SAMPLES 5

float get_avg_bpm(void);

void process_heartbeat(uint16_t ir);

void process(uint16_t ir, uint16_t red);

#endif
