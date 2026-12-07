/**
 * @file can_diagnostics.h
 * @brief Handles inbound 0x300 diagnostic request frames and produces
 *        0x301 diagnostic response frames (READ_STATUS, READ_ERRORS,
 *        CLEAR_ERRORS, RESET_COUNTERS, PING).
 */
#ifndef CAN_DIAGNOSTICS_H
#define CAN_DIAGNOSTICS_H

#include "can/can_frame.h"
#include "app/node_state.h"

void can_diagnostics_init(void);

/**
 * Feed every received frame through here; frames whose ID is not
 * CANID_DIAG_REQUEST are ignored. On a recognised diagnostic command,
 * builds and transmits the corresponding 0x301 response.
 */
void can_diagnostics_handle_frame(const can_frame_t *frame, node_state_t current_state,
                                   uint32_t now_ms);

#endif /* CAN_DIAGNOSTICS_H */
