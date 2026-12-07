# CAN Protocol Specification

This document is the byte-level contract for the application layer defined
in `include/app/can_protocol.h` / `src/can/can_protocol.c`. If you change
one, change the other — the unit tests in `tests/test_can_protocol.c` will
catch drift between the two at build time, not at bus-debug time.

Raw CAN only gives every node an **ID + up to 8 data bytes**. Everything
below — which IDs mean what, and how the 8 bytes are laid out — is a
protocol this project defines, in the same spirit as how real industrial
and automotive stacks (J1939 PGNs, CANopen PDOs) layer meaning on top of
plain CAN frames.

## Bus parameters

| Parameter | Value |
|---|---|
| Bitrate | 500 kbit/s (configurable: 125k / 250k / 500k / 1M) |
| Frame format | Standard (11-bit ID) for all messages below |
| Topology | 2-node bench bus, 120 Ω termination at each physical end, none in the middle |
| Sample point | ~87.5% (MCP2515 default bit-timing tables, see `docs/MCP2515.md`) |

## Message summary

| CAN ID | Name | Direction | DLC | Period / trigger |
|---|---|---|---|---|
| `0x100` | Heartbeat | node → bus (broadcast) | 8 | every 1000 ms |
| `0x200` | Telemetry | node → bus (broadcast) | 8 | every 100 ms |
| `0x300` | Diagnostic request | tool/peer → node | 8 | on demand |
| `0x301` | Diagnostic response | node → requester | 8 | reply to 0x300 |
| `0x400` | Control command | tool/peer → node | 8 | on demand |
| `0x500` | Fault | node → bus (broadcast) | 8 | event-driven, on fault raise/clear |

A production deployment with more than two nodes would typically offset
these bases per node (e.g. `base + node_id`) to avoid collisions; this
bench setup uses fixed IDs since only one node transmits telemetry/heartbeat
at a time per physical unit under test.

---

### `0x100` Heartbeat

| Byte | Field | Type | Notes |
|---|---|---|---|
| 0 | `node_id` | uint8 | 1..254, set at build time (`-DNODE_ID=n`) |
| 1 | `state` | uint8 | `node_state_t`: 0=BOOT 1=INIT 2=OPERATIONAL 3=DEGRADED 4=FAULT 5=RECOVERY |
| 2 | `error_flags` | uint8 (bitfield) | current `fault_manager_active_flags()` — see Fault Codes below |
| 3 | reserved | — | always 0 |
| 4-7 | `uptime_ms` | uint32 LE | milliseconds since boot |

Example: node 1, OPERATIONAL, no faults, 12.345s uptime →
`01 02 00 00 39 30 00 00`

### `0x200` Telemetry

| Byte | Field | Type | Notes |
|---|---|---|---|
| 0-1 | `rpm` | uint16 LE | 0..5000, sourced from the potentiometer ADC (stand-in for a motor/load sensor) |
| 2-3 | `temperature_x10` | int16 LE | degrees C × 10, sourced from the RP2350's internal die-temperature sensor |
| 4 | `motor_state` | uint8 | 0=stopped 1=running 2=braking 3=fault |
| 5 | `fault_flags` | uint8 (bitfield) | same encoding as heartbeat byte 2 |
| 6-7 | reserved | — | always 0 |

Example: RPM 500, temp 5.0°C, running, no faults →
`F4 01 32 00 01 00 00 00`
(0x01F4 = 500; 0x0032 = 50 → 50/10 = 5.0°C)

### `0x300` / `0x301` Diagnostics

| Byte | Field | Notes |
|---|---|---|
| 0 | `command` | see Diagnostic Commands below |
| 1-7 | `payload` | command-specific, see per-command layout |

Diagnostic commands (`diag_command_t`):

| Value | Command | Request payload | Response payload |
|---|---|---|---|
| `0x01` | `READ_STATUS` | unused | `[node_id, state, fault_flags, bus_off(0/1), uptime_lo, uptime_hi, -, -]` |
| `0x02` | `READ_ERRORS` | unused | `[fault_flags, tx_failures, rx_overflows, bus_off_events, bus_off_recoveries, -, -]` (single-byte truncation of the 32-bit counters — enough for bench diagnostics) |
| `0x03` | `CLEAR_ERRORS` | unused | `[0x00, ...]` = acknowledged |
| `0x04` | `RESET_COUNTERS` | unused | `[0x00, ...]` = acknowledged |
| `0x05` | `PING` | unused | `[0xA5, ...]` fixed pattern the requester can assert on |

Any other command value → response echoes `command = 0xFF` (unknown-command marker).

### `0x400` Control command

| Byte | Field | Notes |
|---|---|---|
| 0 | `command` | `control_command_t`: 0=STOP 1=RUN 2=SET_SETPOINT 3=FAULT_RESET |
| 1-2 | `parameter` | uint16 LE — target RPM for `SET_SETPOINT`, unused otherwise |
| 3-7 | reserved | always 0 |

### `0x500` Fault (event-driven)

| Byte | Field | Notes |
|---|---|---|
| 0 | `fault_code` | single bit from the Fault Codes table below; `0x00` means "fault cleared" (sent when bus-off recovery succeeds) |
| 1 | `node_id` | which node raised/cleared it |
| 2-5 | `uptime_ms` | uint32 LE, time of the event |
| 6-7 | reserved | always 0 |

A fault frame is sent **once** when a fault first becomes active
(`fault_manager_raise()` is idempotent — see `docs/ARCHITECTURE.md` §6) so
a stuck condition doesn't spam the bus every loop iteration.

## Fault codes (bitfield, used in heartbeat/telemetry byte and 0x500 byte 0)

| Bit | Macro | Meaning |
|---|---|---|
| `0x01` | `FAULT_OVERCURRENT` | motor current exceeded threshold (hook point for a real current sensor) |
| `0x02` | `FAULT_OVERTEMP` | temperature threshold exceeded (also triggered by the bench push-button long-press) |
| `0x04` | `FAULT_CAN_TIMEOUT` | peer node went silent for > `TELEMETRY_TIMEOUT_MS` (500 ms) |
| `0x08` | `FAULT_SENSOR` | also used locally when a peer's own 0x500 fault frame is observed |
| `0x10` | `FAULT_INTERNAL` | reserved for firmware-detected internal faults |
| `0x20` | `FAULT_BUS_OFF` | MCP2515 EFLG.TXBO set — controller has left the bus |

## Worked example: two-node bench exchange

```
t=0ms     Node 1 -> 0x100 [01 02 00 00 00 00 00 00]   (heartbeat, OPERATIONAL, uptime 0)
t=0ms     Node 2 -> 0x100 [02 02 00 00 00 00 00 00]
t=100ms   Node 1 -> 0x200 [88 13 FA 00 01 00 00 00]   (rpm=5000, 25.0C, running)
t=100ms   Node 2 -> 0x200 [00 00 32 00 00 00 00 00]   (rpm=0, 5.0C, stopped)
t=250ms   Tool   -> 0x300 [05 00 00 00 00 00 00 00]   (PING to node 1)
t=251ms   Node 1 -> 0x301 [05 A5 00 00 00 00 00 00]
t=600ms   Node 1 button held 1s -> 0x500 [02 01 00 02 58 00 00 00] (FAULT_OVERTEMP, uptime 600)
t=600ms   Node 1 -> 0x100 [01 03 02 00 00 02 58 00]   (state now DEGRADED, error_flags=0x02)
```
