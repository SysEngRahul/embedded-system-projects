# Hardware — Wiring, Bring-up & Bus Topology

## Bill of materials (per node — build **two** for a real bus)

| Qty | Part | Notes |
|---|---|---|
| 1 | Raspberry Pi Pico 2 (RP2350) | target MCU |
| 1 | MCP2515 CAN controller breakout | confirm crystal (8 MHz vs 16 MHz) before wiring, see §3 |
| 1 | TJA1050 CAN transceiver breakout | often combined with the MCP2515 on the same cheap module — check yours |
| 1 | 120 Ω resistor | bus termination — only at the two *physical ends* of the bus, never at every node |
| — | breadboard + jumper wires | |
| 1 | 10 kΩ potentiometer | wired to ADC0 (GP26) — stands in for a load/RPM sensor |
| 1 | push button | GP15, active-low, internal pull-up used (no external resistor needed) |
| 1 | LED (+ ~330 Ω resistor) | GP14 — external fault indicator (onboard LED on GP25 is used for status) |
| 1 | USB cable | power + serial debug log (`stdio_usb`) |

## 1. Pico 2 → MCP2515 (SPI0)

| Pico 2 pin | Function | MCP2515 pin |
|---|---|---|
| GP18 | SPI0 SCK | SCK |
| GP19 | SPI0 MOSI | SI |
| GP16 | SPI0 MISO | SO |
| GP17 | GPIO (bit-banged CS) | CS |
| GP20 | GPIO IRQ (falling edge) | INT |
| 3V3 | power | VCC |
| GND | ground | GND |

```
             Pico 2
        ┌──────────────┐
GP18 ───┤ SPI SCK      ├──── SCK
GP19 ───┤ SPI MOSI     ├──── SI
GP16 ───┤ SPI MISO     ├──── SO
GP17 ───┤ GPIO CS      ├──── CS
GP20 ◄──┤ GPIO IRQ     ├──── INT
        └──────────────┘
                 │
                 ▼
              MCP2515
```

All of these are defined in one place: `include/board/board_config.h` — if
your breakout needs different pins, that is the only file to edit.

## 2. MCP2515 → TJA1050 → bus

```
MCP2515             TJA1050
────────             ───────
TXCAN ─────────────► TXD
RXCAN ◄───────────── RXD
                     │
                     ├──── CANH
                     └──── CANL
```

Power pins vary by breakout — many cheap "MCP2515 module" boards integrate
the crystal, MCP2515 and TJA1050 (or SN65HVD230/similar) on one PCB with a
single VCC/GND pair; others expose them separately. **Identify your exact
module before wiring** rather than trusting a generic pinout — assumptions
here are how magic smoke escapes.

> **Note on the TJA1050**: NXP lists this part as end-of-life/legacy. It
> is fine for this bench/portfolio build — use what's available — but a
> new production design should use a currently-supported transceiver
> selected for the required voltage rail, EMC performance, fault
> protection and standby current.

## 3. MCP2515 crystal — 8 MHz vs 16 MHz

Check the small silver crystal can on your breakout for its marking (e.g.
`8.000` or `16.000`) and set the matching build option:

```c
// include/board/board_config.h
#define BOARD_MCP2515_OSC_8MHZ   1   // <- default
#define BOARD_MCP2515_OSC_16MHZ  0
```

Getting this wrong is the #1 cause of "the MCP2515 SPI works fine but CAN
never actually talks to anything" — the CNF1/CNF2/CNF3 bit-timing values
in `drivers/mcp2515.c` are crystal-specific, and a mismatch silently
produces a bit rate that isn't actually 500 kbit/s.

## 4. Two-node bus topology and termination

```
             120 Ω                                    120 Ω
               │                                         │
               ▼                                         ▼
       ┌───────────────┐   CANH ───────────────  ┌───────────────┐
       │    NODE A      │                         │    NODE B     │
       │ Pico2+MCP2515  │   CANL ───────────────  │ Pico2+MCP2515 │
       │ +TJA1050       │                         │ +TJA1050      │
       └───────────────┘                         └───────────────┘
```

- Termination: **120 Ω between CANH and CANL at each physical end of the
  bus only** — two resistors total for a two-node bus, not one per node.
- Both nodes share CANH, CANL and a common ground reference.
- Recommended bring-up bitrate: **500 kbit/s**. Once both nodes are
  confirmed working, 125k/250k/1M can be tried by changing
  `BOARD_CAN_BITRATE_BPS` in `board_config.h` (rebuild **both** nodes to
  match — a bitrate mismatch looks identical to a wiring fault on a scope).

## 5. Onboard sensors used by the firmware

| Signal | Pico 2 pin | Used for |
|---|---|---|
| Potentiometer wiper | GP26 / ADC0 | simulated motor RPM/load in telemetry (`0x200` byte 0-1) |
| Internal die temperature | ADC channel 4 (no external pin) | simulated motor temperature in telemetry (`0x200` byte 2-3) |
| Onboard LED | GP25 | node state indicator (solid=OPERATIONAL, slow blink=DEGRADED/RECOVERY, fast blink=FAULT) |
| External fault LED | GP14 | lit whenever any fault is active |
| Push button | GP15 | short press = diagnostic PING; long press (≥1s) = inject a simulated overtemp fault, to exercise the fault/recovery path on the bench |

## 6. Bring-up checklist

1. Wire one node fully (§1-2), leave the second node disconnected.
2. Flash and open the USB serial console — you should see periodic
   `[node 1] state=OPERATIONAL ...` debug lines even with no CAN peer
   present (the node runs standalone; `FAULT_CAN_TIMEOUT` only appears
   once a peer *was* seen and then went silent, not before first contact).
3. Wire the second node, add both termination resistors, power both boards.
4. Confirm both nodes' state settles to `OPERATIONAL` and the fault LED
   is off on both.
5. Use `tools/can_monitor.py` (via a USB-CAN adapter tapped onto the bus,
   or a SocketCAN interface) to watch `0x100`/`0x200` frames arriving from
   both nodes at the expected 1000 ms / 100 ms cadence.
6. Try `tools/can_injector.py --ping` and confirm a `0x301` response.
7. Long-press the button on one node and confirm: fault LED lights, a
   `0x500` frame appears, and the peer node's heartbeat `error_flags`
   picks up `FAULT_SENSOR` shortly after (cross-node fault propagation).
