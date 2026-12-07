/**
 * @file can_protocol.h
 * @brief Application-layer message set carried over the raw CAN frames.
 *        Full byte-level layout is documented in docs/CAN_PROTOCOL.md -
 *        keep the two in sync when changing anything here.
 *
 * CAN itself only gives us an ID + up to 8 data bytes; everything below
 * is a protocol this project defines on top of that, modelled after how
 * real industrial/automotive CAN application layers (J1939-style status
 * groups, heartbeats, diagnostic services) are organised.
 */
#ifndef CAN_PROTOCOL_H
#define CAN_PROTOCOL_H

#include <stdint.h>
#include "can/can_frame.h"
#include "app/node_state.h"

/* ---------------------------------------------------------------------
 * Base (standard, 11-bit) CAN IDs.
 * Real deployments would offset these per-node (e.g. base + node_id) to
 * support multiple nodes without collisions; this project's two-node
 * bench setup uses fixed IDs per direction, defined in CAN_PROTOCOL.md.
 * ------------------------------------------------------------------- */
#define CANID_HEARTBEAT     0x100u
#define CANID_TELEMETRY     0x200u
#define CANID_DIAG_REQUEST  0x300u
#define CANID_DIAG_RESPONSE 0x301u
#define CANID_CONTROL_CMD   0x400u
#define CANID_FAULT         0x500u

#define HEARTBEAT_PERIOD_MS    1000u
#define TELEMETRY_PERIOD_MS    100u
#define TELEMETRY_TIMEOUT_MS   500u   /* watchdog: peer telemetry silence */

/* ---------------------------------------------------------------------
 * 0x100 Heartbeat  (DLC = 8, period 1000 ms)
 *   byte0    node_id
 *   byte1    node_state (node_state_t)
 *   byte2    error_flags (bitfield, see FAULT_* below)
 *   byte3    reserved (0)
 *   byte4-7  uptime_ms (uint32, little-endian)
 * ------------------------------------------------------------------- */
typedef struct {
    uint8_t  node_id;
    uint8_t  state;
    uint8_t  error_flags;
    uint32_t uptime_ms;
} can_heartbeat_t;

void can_protocol_encode_heartbeat(const can_heartbeat_t *hb, can_frame_t *out);
void can_protocol_decode_heartbeat(const can_frame_t *in, can_heartbeat_t *hb);

/* ---------------------------------------------------------------------
 * 0x200 Telemetry (DLC = 8, period 100 ms)
 *   byte0-1  rpm            (uint16, LE, 0..~6000)
 *   byte2-3  temperature_x10 (int16, LE, degrees C * 10)
 *   byte4    motor_state     (0=stopped,1=running,2=braking,3=fault)
 *   byte5    fault_flags     (bitfield)
 *   byte6-7  reserved
 * ------------------------------------------------------------------- */
typedef enum {
    MOTOR_STATE_STOPPED = 0,
    MOTOR_STATE_RUNNING = 1,
    MOTOR_STATE_BRAKING = 2,
    MOTOR_STATE_FAULT   = 3,
} motor_state_t;

typedef struct {
    uint16_t rpm;
    int16_t  temperature_x10;
    uint8_t  motor_state;
    uint8_t  fault_flags;
} can_telemetry_t;

void can_protocol_encode_telemetry(const can_telemetry_t *t, can_frame_t *out);
void can_protocol_decode_telemetry(const can_frame_t *in, can_telemetry_t *t);

/* ---------------------------------------------------------------------
 * 0x300 Diagnostic request / 0x301 Diagnostic response
 *   byte0    command (diag_command_t)
 *   byte1..7 command-specific payload
 * ------------------------------------------------------------------- */
typedef enum {
    DIAG_CMD_READ_STATUS     = 0x01,
    DIAG_CMD_READ_ERRORS     = 0x02,
    DIAG_CMD_CLEAR_ERRORS    = 0x03,
    DIAG_CMD_RESET_COUNTERS  = 0x04,
    DIAG_CMD_PING            = 0x05,
} diag_command_t;

typedef struct {
    uint8_t command;
    uint8_t payload[7];
} can_diag_msg_t;

void can_protocol_encode_diag(const can_diag_msg_t *m, uint32_t id, can_frame_t *out);
void can_protocol_decode_diag(const can_frame_t *in, can_diag_msg_t *m);

/* ---------------------------------------------------------------------
 * 0x400 Control command
 *   byte0    command (control_command_t)
 *   byte1-2  parameter (uint16, LE) - e.g. target RPM
 *   byte3-7  reserved
 * ------------------------------------------------------------------- */
typedef enum {
    CTRL_CMD_STOP        = 0x00,
    CTRL_CMD_RUN         = 0x01,
    CTRL_CMD_SET_SETPOINT = 0x02,
    CTRL_CMD_FAULT_RESET = 0x03,
} control_command_t;

typedef struct {
    uint8_t  command;
    uint16_t parameter;
} can_control_t;

void can_protocol_encode_control(const can_control_t *c, can_frame_t *out);
void can_protocol_decode_control(const can_frame_t *in, can_control_t *c);

/* ---------------------------------------------------------------------
 * 0x500 Fault frame (event-driven, not periodic)
 *   byte0    fault_code (see FAULT_* bit values, sent as an index 0..7)
 *   byte1    node_id
 *   byte2-5  uptime_ms at time of fault (uint32, LE)
 *   byte6-7  reserved
 * ------------------------------------------------------------------- */
#define FAULT_OVERCURRENT   0x01
#define FAULT_OVERTEMP      0x02
#define FAULT_CAN_TIMEOUT   0x04
#define FAULT_SENSOR        0x08
#define FAULT_INTERNAL      0x10
#define FAULT_BUS_OFF       0x20

typedef struct {
    uint8_t  fault_code;   /* one of FAULT_* (single bit) */
    uint8_t  node_id;
    uint32_t uptime_ms;
} can_fault_t;

void can_protocol_encode_fault(const can_fault_t *f, can_frame_t *out);
void can_protocol_decode_fault(const can_frame_t *in, can_fault_t *f);

#endif /* CAN_PROTOCOL_H */
