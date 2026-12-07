/**
 * @file telemetry.h
 * @brief Periodic 0x200 telemetry transmission, sourced from real onboard
 *        sensors: a potentiometer on ADC0 (GP26) stands in for a motor
 *        load/RPM sensor, and the RP2350's internal die-temperature
 *        sensor (ADC channel 4) stands in for a motor temperature probe.
 */
#ifndef TELEMETRY_H
#define TELEMETRY_H

#include <stdint.h>
#include "app/can_protocol.h"

/** Configure ADC hardware for the potentiometer + internal temp sensor. */
void telemetry_init(void);

/**
 * Call every main-loop iteration. Internally rate-limits itself to
 * TELEMETRY_PERIOD_MS, samples the sensors and transmits a 0x200 frame.
 * `motor_state` and `fault_flags` are supplied by the application/fault
 * manager so telemetry reflects the node's actual operating condition.
 */
void telemetry_poll(uint32_t now_ms, uint8_t motor_state, uint8_t fault_flags);

/** Latest sampled values, for local diagnostics / logging. */
void telemetry_get_last_sample(can_telemetry_t *out);

#endif /* TELEMETRY_H */
