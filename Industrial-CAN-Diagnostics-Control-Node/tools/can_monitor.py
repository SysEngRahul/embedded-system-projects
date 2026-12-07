#!/usr/bin/env python3
"""
can_monitor.py — passive bus monitor for the Industrial CAN Diagnostics &
Control Node bench setup.

Decodes the project's application-layer messages (see docs/CAN_PROTOCOL.md)
as they arrive: heartbeat (0x100), telemetry (0x200), diagnostic
request/response (0x300/0x301), control command (0x400) and fault (0x500).

Requires: pip install python-can

Usage:
    # SocketCAN (Linux, e.g. a USB-CAN adapter bound to can0)
    python3 can_monitor.py --channel can0 --bustype socketcan

    # slcan-style USB-CAN adapter (e.g. many cheap MCP2515-to-USB dongles)
    python3 can_monitor.py --channel /dev/ttyACM0 --bustype slcan --bitrate 500000

    # Only show telemetry and fault frames
    python3 can_monitor.py --channel can0 --bustype socketcan --filter 0x200 0x500
"""
import argparse
import struct
import sys
import time

try:
    import can
except ImportError:
    print("This tool requires python-can: pip install python-can", file=sys.stderr)
    sys.exit(1)

CANID_HEARTBEAT = 0x100
CANID_TELEMETRY = 0x200
CANID_DIAG_REQUEST = 0x300
CANID_DIAG_RESPONSE = 0x301
CANID_CONTROL_CMD = 0x400
CANID_FAULT = 0x500

NODE_STATE_NAMES = ["BOOT", "INIT", "OPERATIONAL", "DEGRADED", "FAULT", "RECOVERY"]
MOTOR_STATE_NAMES = ["stopped", "running", "braking", "fault"]

FAULT_BITS = [
    (0x01, "OVERCURRENT"),
    (0x02, "OVERTEMP"),
    (0x04, "CAN_TIMEOUT"),
    (0x08, "SENSOR"),
    (0x10, "INTERNAL"),
    (0x20, "BUS_OFF"),
]

DIAG_COMMAND_NAMES = {
    0x01: "READ_STATUS",
    0x02: "READ_ERRORS",
    0x03: "CLEAR_ERRORS",
    0x04: "RESET_COUNTERS",
    0x05: "PING",
}

CONTROL_COMMAND_NAMES = {0x00: "STOP", 0x01: "RUN", 0x02: "SET_SETPOINT", 0x03: "FAULT_RESET"}


def decode_fault_flags(flags: int) -> str:
    active = [name for bit, name in FAULT_BITS if flags & bit]
    return "|".join(active) if active else "none"


def state_name(v: int) -> str:
    return NODE_STATE_NAMES[v] if 0 <= v < len(NODE_STATE_NAMES) else f"UNKNOWN({v})"


def decode_heartbeat(data: bytes) -> str:
    node_id, state, error_flags, _reserved = data[0], data[1], data[2], data[3]
    uptime_ms = struct.unpack_from("<I", data, 4)[0]
    return (f"HEARTBEAT  node={node_id} state={state_name(state)} "
            f"faults={decode_fault_flags(error_flags)} uptime={uptime_ms}ms")


def decode_telemetry(data: bytes) -> str:
    rpm = struct.unpack_from("<H", data, 0)[0]
    temp_x10 = struct.unpack_from("<h", data, 2)[0]
    motor_state = data[4]
    fault_flags = data[5]
    motor_name = MOTOR_STATE_NAMES[motor_state] if motor_state < 4 else f"?({motor_state})"
    return (f"TELEMETRY  rpm={rpm} temp={temp_x10/10.0:.1f}C motor={motor_name} "
            f"faults={decode_fault_flags(fault_flags)}")


def decode_diag_request(data: bytes) -> str:
    cmd = data[0]
    name = DIAG_COMMAND_NAMES.get(cmd, f"0x{cmd:02X}")
    return f"DIAG REQ   command={name} payload={data[1:].hex()}"


def decode_diag_response(data: bytes) -> str:
    cmd = data[0]
    name = DIAG_COMMAND_NAMES.get(cmd, "UNKNOWN" if cmd == 0xFF else f"0x{cmd:02X}")
    return f"DIAG RESP  command={name} payload={data[1:].hex()}"


def decode_control(data: bytes) -> str:
    cmd = data[0]
    param = struct.unpack_from("<H", data, 1)[0]
    name = CONTROL_COMMAND_NAMES.get(cmd, f"0x{cmd:02X}")
    return f"CONTROL    command={name} parameter={param}"


def decode_fault(data: bytes) -> str:
    fault_code = data[0]
    node_id = data[1]
    uptime_ms = struct.unpack_from("<I", data, 2)[0]
    if fault_code == 0:
        return f"FAULT      node={node_id} CLEARED at uptime={uptime_ms}ms"
    name = dict(FAULT_BITS).get(fault_code, f"0x{fault_code:02X}")
    return f"FAULT      node={node_id} RAISED {name} at uptime={uptime_ms}ms"


DECODERS = {
    CANID_HEARTBEAT: decode_heartbeat,
    CANID_TELEMETRY: decode_telemetry,
    CANID_DIAG_REQUEST: decode_diag_request,
    CANID_DIAG_RESPONSE: decode_diag_response,
    CANID_CONTROL_CMD: decode_control,
    CANID_FAULT: decode_fault,
}


def main():
    ap = argparse.ArgumentParser(description="Monitor the industrial CAN node's application-layer traffic")
    ap.add_argument("--channel", required=True, help="e.g. can0, or /dev/ttyACM0 for slcan")
    ap.add_argument("--bustype", default="socketcan", help="python-can interface type (default: socketcan)")
    ap.add_argument("--bitrate", type=int, default=500000, help="bus bitrate (default: 500000)")
    ap.add_argument("--filter", nargs="*", type=lambda x: int(x, 0), default=None,
                     help="only show these CAN IDs, e.g. --filter 0x200 0x500")
    args = ap.parse_args()

    bus_kwargs = {"channel": args.channel, "bustype": args.bustype}
    if args.bustype != "socketcan":
        bus_kwargs["bitrate"] = args.bitrate

    print(f"Opening {args.bustype} channel {args.channel} ...")
    with can.interface.Bus(**bus_kwargs) as bus:
        print("Listening (Ctrl+C to stop)...\n")
        try:
            while True:
                msg = bus.recv(timeout=1.0)
                if msg is None:
                    continue
                if args.filter is not None and msg.arbitration_id not in args.filter:
                    continue
                decoder = DECODERS.get(msg.arbitration_id)
                ts = time.strftime("%H:%M:%S", time.localtime(msg.timestamp))
                if decoder:
                    try:
                        line = decoder(bytes(msg.data))
                    except (struct.error, IndexError):
                        line = f"(malformed frame, DLC={msg.dlc})"
                    print(f"[{ts}] 0x{msg.arbitration_id:03X}  {line}")
                else:
                    print(f"[{ts}] 0x{msg.arbitration_id:03X}  (unrecognised ID) data={msg.data.hex()}")
        except KeyboardInterrupt:
            print("\nStopped.")


if __name__ == "__main__":
    main()
