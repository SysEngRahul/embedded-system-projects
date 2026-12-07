/**
 * @file application.h
 * @brief Ties together can_manager, the node state machine and the
 *        heartbeat/telemetry/diagnostics/fault services into the single
 *        cooperative main loop run from main.c.
 */
#ifndef APPLICATION_H
#define APPLICATION_H

/** One-time bring-up: SPI/MCP2515, GPIO, ADC, all services. Blocks/loops
 *  internally until CAN hardware init succeeds, driving the fault LED
 *  and state machine into NODE_STATE_FAULT if init keeps failing. */
void application_init(void);

/** Runs forever. Cooperative super-loop - never returns. */
void application_run(void);

#endif /* APPLICATION_H */
