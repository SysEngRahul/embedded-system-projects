#!/usr/bin/env python3
"""
can_injector.py — sends application-layer frames to the Industrial CAN
Diagnostics & Control Node for bench testing (see docs/TEST_PLAN.md,
Level 3 scenarios).

Requires: pip install python-can

Examples:
    # Ping the node and print the 0x301 response
    python3 can_injector.py --channel can0 --bustype socketcan --ping

    # Tell it to run at 3000 RPM setpoint
    python3 can_injector.py --channel can0 --bustype socketcan --run --setpoint 3000

    # Stop the motor
    python3 can_injector.py --channel can0 --bustype socketcan --stop

    # Ask for status / error counters
    python3 can_injector.py --channel can0 --bustype socketcan --read-status
    python3 can_injector.py --channel can0 --bustype socketcan --read-errors

    # Clear latched faults on the node
    python3 can_injector.py --channel can0 --bustype socketcan --clear-errors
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

CANID_DIAG_REQUEST = 0x300
CANID_DIAG_RESPONSE = 0x301
CANID_CONTROL_CMD = 0x400

DIAG_CMD_READ_STATUS = 0x01
DIAG_CMD_READ_ERRORS = 0x02
DIAG_CMD_CLEAR_ERRORS = 0x03
DIAG_CMD_RESET_COUNTERS = 0x04
DIAG_CMD_PING = 0x05

CTRL_CMD_STOP = 0x00
CTRL_CMD_RUN = 0x01
CTRL_CMD_SET_SETPOINT = 0x02
CTRL_CMD_FAULT_RESET = 0x03


def send_diag(bus: "can.BusABC", command: int, payload: bytes = b"", wait_reply: bool = True):
    data = bytes([command]) + payload.ljust(7, b"\x00")
    msg = can.Message(arbitration_id=CANID_DIAG_REQUEST, data=data, is_extended_id=False)
    bus.send(msg)
    print(f"-> sent DIAG REQ command=0x{command:02X} payload={payload.hex()}")

    if not wait_reply:
        return None

    deadline = time.time() + 1.0
    while time.time() < deadline:
        reply = bus.recv(timeout=0.2)
        if reply is None:
            continue
        if reply.arbitration_id == CANID_DIAG_RESPONSE:
            print(f"<- got  DIAG RESP command=0x{reply.data[0]:02X} payload={reply.data[1:].hex()}")
            return reply
    print("   (no response within 1s - is the node powered and on the bus?)")
    return None


def send_control(bus: "can.BusABC", command: int, parameter: int = 0):
    data = bytes([command]) + struct.pack("<H", parameter) + b"\x00" * 5
    msg = can.Message(arbitration_id=CANID_CONTROL_CMD, data=data, is_extended_id=False)
    bus.send(msg)
    print(f"-> sent CONTROL command=0x{command:02X} parameter={parameter}")


def main():
    ap = argparse.ArgumentParser(description="Inject diagnostic/control frames onto the CAN bus")
    ap.add_argument("--channel", required=True)
    ap.add_argument("--bustype", default="socketcan")
    ap.add_argument("--bitrate", type=int, default=500000)

    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--ping", action="store_true", help="DIAG_CMD_PING")
    g.add_argument("--read-status", action="store_true", help="DIAG_CMD_READ_STATUS")
    g.add_argument("--read-errors", action="store_true", help="DIAG_CMD_READ_ERRORS")
    g.add_argument("--clear-errors", action="store_true", help="DIAG_CMD_CLEAR_ERRORS")
    g.add_argument("--reset-counters", action="store_true", help="DIAG_CMD_RESET_COUNTERS")
    g.add_argument("--run", action="store_true", help="CTRL_CMD_RUN (combine with --setpoint)")
    g.add_argument("--stop", action="store_true", help="CTRL_CMD_STOP")
    g.add_argument("--fault-reset", action="store_true", help="CTRL_CMD_FAULT_RESET")

    ap.add_argument("--setpoint", type=int, default=0, help="RPM setpoint, used with --run")
    args = ap.parse_args()

    bus_kwargs = {"channel": args.channel, "bustype": args.bustype}
    if args.bustype != "socketcan":
        bus_kwargs["bitrate"] = args.bitrate

    with can.interface.Bus(**bus_kwargs) as bus:
        if args.ping:
            send_diag(bus, DIAG_CMD_PING)
        elif args.read_status:
            send_diag(bus, DIAG_CMD_READ_STATUS)
        elif args.read_errors:
            send_diag(bus, DIAG_CMD_READ_ERRORS)
        elif args.clear_errors:
            send_diag(bus, DIAG_CMD_CLEAR_ERRORS)
        elif args.reset_counters:
            send_diag(bus, DIAG_CMD_RESET_COUNTERS)
        elif args.run:
            send_control(bus, CTRL_CMD_RUN)
            if args.setpoint:
                send_control(bus, CTRL_CMD_SET_SETPOINT, args.setpoint)
        elif args.stop:
            send_control(bus, CTRL_CMD_STOP)
        elif args.fault_reset:
            send_control(bus, CTRL_CMD_FAULT_RESET)


if __name__ == "__main__":
    main()
