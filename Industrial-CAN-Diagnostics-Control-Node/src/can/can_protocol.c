/**
 * @file can_protocol.c
 * @brief Encode/decode routines for the application-layer message set
 *        defined in include/app/can_protocol.h. Pure functions, no
 *        hardware access - fully unit-testable on the host (see tests/).
 */
#include "app/can_protocol.h"
#include <string.h>

static void put_u16le(uint8_t *buf, uint16_t v)
{
    buf[0] = (uint8_t)(v & 0xFF);
    buf[1] = (uint8_t)((v >> 8) & 0xFF);
}
static uint16_t get_u16le(const uint8_t *buf)
{
    return (uint16_t)(buf[0] | ((uint16_t)buf[1] << 8));
}
static void put_u32le(uint8_t *buf, uint32_t v)
{
    buf[0] = (uint8_t)(v & 0xFF);
    buf[1] = (uint8_t)((v >> 8) & 0xFF);
    buf[2] = (uint8_t)((v >> 16) & 0xFF);
    buf[3] = (uint8_t)((v >> 24) & 0xFF);
}
static uint32_t get_u32le(const uint8_t *buf)
{
    return (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) |
           ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
}

/* ---- Heartbeat ---- */
void can_protocol_encode_heartbeat(const can_heartbeat_t *hb, can_frame_t *out)
{
    can_frame_init(out, CANID_HEARTBEAT, false);
    out->dlc = 8;
    out->data[0] = hb->node_id;
    out->data[1] = hb->state;
    out->data[2] = hb->error_flags;
    out->data[3] = 0;
    put_u32le(&out->data[4], hb->uptime_ms);
}

void can_protocol_decode_heartbeat(const can_frame_t *in, can_heartbeat_t *hb)
{
    hb->node_id     = in->data[0];
    hb->state       = in->data[1];
    hb->error_flags = in->data[2];
    hb->uptime_ms   = get_u32le(&in->data[4]);
}

/* ---- Telemetry ---- */
void can_protocol_encode_telemetry(const can_telemetry_t *t, can_frame_t *out)
{
    can_frame_init(out, CANID_TELEMETRY, false);
    out->dlc = 8;
    put_u16le(&out->data[0], t->rpm);
    put_u16le(&out->data[2], (uint16_t)t->temperature_x10);
    out->data[4] = t->motor_state;
    out->data[5] = t->fault_flags;
    out->data[6] = 0;
    out->data[7] = 0;
}

void can_protocol_decode_telemetry(const can_frame_t *in, can_telemetry_t *t)
{
    t->rpm              = get_u16le(&in->data[0]);
    t->temperature_x10  = (int16_t)get_u16le(&in->data[2]);
    t->motor_state      = in->data[4];
    t->fault_flags       = in->data[5];
}

/* ---- Diagnostics ---- */
void can_protocol_encode_diag(const can_diag_msg_t *m, uint32_t id, can_frame_t *out)
{
    can_frame_init(out, id, false);
    out->dlc = 8;
    out->data[0] = m->command;
    memcpy(&out->data[1], m->payload, sizeof(m->payload));
}

void can_protocol_decode_diag(const can_frame_t *in, can_diag_msg_t *m)
{
    m->command = in->data[0];
    memcpy(m->payload, &in->data[1], sizeof(m->payload));
}

/* ---- Control ---- */
void can_protocol_encode_control(const can_control_t *c, can_frame_t *out)
{
    can_frame_init(out, CANID_CONTROL_CMD, false);
    out->dlc = 8;
    out->data[0] = c->command;
    put_u16le(&out->data[1], c->parameter);
}

void can_protocol_decode_control(const can_frame_t *in, can_control_t *c)
{
    c->command   = in->data[0];
    c->parameter = get_u16le(&in->data[1]);
}

/* ---- Fault ---- */
void can_protocol_encode_fault(const can_fault_t *f, can_frame_t *out)
{
    can_frame_init(out, CANID_FAULT, false);
    out->dlc = 8;
    out->data[0] = f->fault_code;
    out->data[1] = f->node_id;
    put_u32le(&out->data[2], f->uptime_ms);
    out->data[6] = 0;
    out->data[7] = 0;
}

void can_protocol_decode_fault(const can_frame_t *in, can_fault_t *f)
{
    f->fault_code = in->data[0];
    f->node_id    = in->data[1];
    f->uptime_ms  = get_u32le(&in->data[2]);
}
