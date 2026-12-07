# Industrial CAN Diagnostics & Control Node

**Raspberry Pi Pico 2 (RP2350) · Embedded C · MCP2515 · TJA1050 · CAN 2.0A**

An embedded CAN node built around an RP2350 microcontroller, an MCP2515
SPI CAN controller and a TJA1050 CAN transceiver: transmits periodic
heartbeat/telemetry, answers diagnostic requests, accepts control
commands, detects and reports faults (including MCP2515 bus-off, with
automatic recovery), and drives real onboard sensors (a potentiometer and
the MCU's internal temperature sensor) into the telemetry stream.

This is the MCU-firmware half of a two-project embedded portfolio; its
companion project is a BeagleBone Black / Linux / C++17 / MQTT IoT node —
see `docs/INTERVIEW.md` for how the two are meant to be presented together.

## Why this project exists

Most "CAN + Arduino" demos call a library's `sendCAN()` and stop there.
This one implements the actual stack end to end — SPI transactions,
MCP2515 register-level bit-timing configuration, interrupt-driven RX,
hardware acceptance filters/masks, TX buffer management, bus-off
detection and recovery — because *that* is what demonstrates firmware
engineering, not application-layer familiarity with a vendor SDK.

```
Application layer (heartbeat / telemetry / diagnostics / control / fault)
        │
CAN protocol (encode/decode, pure C, unit-tested with no hardware at all)
        │
CAN manager (interrupt-driven RX, TX queueing, bus-off detection/recovery)
        │
MCP2515 driver (registers, bit timing, filters, TX/RX buffers)
        │
SPI driver (RP2350 SPI0 HAL)
```

See `docs/ARCHITECTURE.md` for the full block diagram and sequence flows.

## Quick start

### 1. Build the firmware

Requires the [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk).

```bash
export PICO_SDK_PATH=/path/to/pico-sdk
mkdir build && cd build
cmake -DPICO_BOARD=pico2 -DNODE_ID=1 ..
make -j4
# -> industrial_can_node.uf2, drag onto the Pico 2 in BOOTSEL mode
```

Build a second unit for a real bus with `-DNODE_ID=2`.

### 2. Run the host-side unit tests (no hardware needed)

```bash
cmake -S tests -B build-tests
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

All three suites (`can_protocol`, `mcp2515`, `fault_manager`) pass against
mocked SPI/CAN layers — see `docs/TEST_PLAN.md`.

### 3. Wire the hardware

See `docs/HARDWARE.md` for the full pin table, crystal-frequency note, and
two-node bus/termination topology.

### 4. Watch it on the bus

```bash
pip install python-can
python3 tools/can_monitor.py --channel can0 --bustype socketcan
python3 tools/can_injector.py --channel can0 --bustype socketcan --ping
```

## Project layout

```
industrial-can-node/
├── CMakeLists.txt            firmware build (Pico SDK)
├── pico_sdk_import.cmake
├── include/                  public headers, mirrors src/ layout
│   ├── app/                  application.h, can_protocol.h, node_state.h
│   ├── drivers/               spi.h, mcp2515.h
│   ├── can/                   can_frame.h, can_manager.h, can_diagnostics.h
│   ├── services/               heartbeat.h, telemetry.h, fault_manager.h, watchdog.h
│   └── board/                  board_config.h  (all pin mappings live here)
├── src/                       implementation, mirrors include/
├── tests/                     host-side unit tests + mocks (CMake project of its own)
├── docs/
│   ├── ARCHITECTURE.md        block diagram, RX/TX flows, state machine, bus-off recovery (Mermaid)
│   ├── CAN_PROTOCOL.md        byte-level spec for every frame
│   ├── HARDWARE.md            wiring, crystal note, bus topology, bring-up checklist
│   ├── MCP2515.md             driver design rationale
│   ├── TEST_PLAN.md           3-level test plan (unit / single-node bench / two-node bus)
│   └── INTERVIEW.md           talking points tied to specific files
└── tools/
    ├── can_monitor.py         passive bus decoder (python-can)
    └── can_injector.py        sends diagnostic/control frames for bench testing
```

## Firmware features

- MCP2515 driver: reset, bit-timing (8/16 MHz × 125k/250k/500k/1Mbit),
  mode control, acceptance masks/filters, TX/RX buffers, error/status
- Interrupt-driven RX (short ISR, real work deferred to the main loop)
- Application-layer protocol: heartbeat, telemetry, diagnostics, control,
  fault frames — see `docs/CAN_PROTOCOL.md`
- Node state machine: BOOT → INIT → OPERATIONAL ↔ DEGRADED ↔ FAULT → RECOVERY
- Fault manager: idempotent fault raising, bus-off detection with
  exponential-backoff recovery
- Two independent watchdogs: CAN-peer liveness + RP2350 hardware watchdog
- Real sensor telemetry: potentiometer (ADC0) for simulated motor load/RPM,
  RP2350 internal die-temperature sensor for simulated motor temperature
- Onboard status/fault LEDs and a debounced push button (short press =
  diagnostic ping, long press = fault injection for bench testing)

## License

Portfolio/educational project — use freely.
