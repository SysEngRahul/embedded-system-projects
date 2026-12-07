/**
 * @file test_can_protocol.c
 * @brief Host-side tests for include/app/can_protocol.h encode/decode.
 *        No test framework dependency - plain asserts, exit(1) on
 *        failure so it works directly under `ctest`.
 */
#include "app/can_protocol.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static int g_failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                    \
        if (!(cond)) {                                                      \
            fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            g_failures++;                                                   \
        }                                                                   \
    } while (0)

static void test_heartbeat_roundtrip(void)
{
    can_heartbeat_t hb = { .node_id = 3, .state = 2, .error_flags = 0x05, .uptime_ms = 123456u };
    can_frame_t frame;
    can_protocol_encode_heartbeat(&hb, &frame);

    CHECK(frame.id == CANID_HEARTBEAT);
    CHECK(frame.extended == false);
    CHECK(frame.dlc == 8);

    can_heartbeat_t decoded;
    can_protocol_decode_heartbeat(&frame, &decoded);
    CHECK(decoded.node_id == hb.node_id);
    CHECK(decoded.state == hb.state);
    CHECK(decoded.error_flags == hb.error_flags);
    CHECK(decoded.uptime_ms == hb.uptime_ms);
}

static void test_telemetry_roundtrip_negative_temperature(void)
{
    can_telemetry_t t = {
        .rpm = 4200,
        .temperature_x10 = -155, /* -15.5 C: exercise signed handling */
        .motor_state = MOTOR_STATE_RUNNING,
        .fault_flags = 0,
    };
    can_frame_t frame;
    can_protocol_encode_telemetry(&t, &frame);

    can_telemetry_t decoded;
    can_protocol_decode_telemetry(&frame, &decoded);

    CHECK(decoded.rpm == t.rpm);
    CHECK(decoded.temperature_x10 == t.temperature_x10);
    CHECK(decoded.motor_state == t.motor_state);
    CHECK(decoded.fault_flags == t.fault_flags);
}

static void test_diag_request_response_roundtrip(void)
{
    can_diag_msg_t req = { .command = DIAG_CMD_READ_ERRORS,
                            .payload = { 1, 2, 3, 4, 5, 6, 7 } };
    can_frame_t frame;
    can_protocol_encode_diag(&req, CANID_DIAG_REQUEST, &frame);
    CHECK(frame.id == CANID_DIAG_REQUEST);

    can_diag_msg_t decoded;
    can_protocol_decode_diag(&frame, &decoded);
    CHECK(decoded.command == req.command);
    CHECK(memcmp(decoded.payload, req.payload, sizeof(req.payload)) == 0);
}

static void test_control_command_roundtrip(void)
{
    can_control_t c = { .command = CTRL_CMD_SET_SETPOINT, .parameter = 3300 };
    can_frame_t frame;
    can_protocol_encode_control(&c, &frame);
    CHECK(frame.id == CANID_CONTROL_CMD);

    can_control_t decoded;
    can_protocol_decode_control(&frame, &decoded);
    CHECK(decoded.command == c.command);
    CHECK(decoded.parameter == c.parameter);
}

static void test_fault_frame_roundtrip(void)
{
    can_fault_t f = { .fault_code = FAULT_OVERTEMP, .node_id = 2, .uptime_ms = 999000u };
    can_frame_t frame;
    can_protocol_encode_fault(&f, &frame);
    CHECK(frame.id == CANID_FAULT);

    can_fault_t decoded;
    can_protocol_decode_fault(&frame, &decoded);
    CHECK(decoded.fault_code == f.fault_code);
    CHECK(decoded.node_id == f.node_id);
    CHECK(decoded.uptime_ms == f.uptime_ms);
}

int main(void)
{
    test_heartbeat_roundtrip();
    test_telemetry_roundtrip_negative_temperature();
    test_diag_request_response_roundtrip();
    test_control_command_roundtrip();
    test_fault_frame_roundtrip();

    if (g_failures == 0) {
        printf("test_can_protocol: all tests passed\n");
        return 0;
    }
    fprintf(stderr, "test_can_protocol: %d failure(s)\n", g_failures);
    return 1;
}
