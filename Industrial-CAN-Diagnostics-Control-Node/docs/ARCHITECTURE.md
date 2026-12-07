# Architecture — Industrial CAN Diagnostics & Control Node

Platform: **Raspberry Pi Pico 2 (RP2350)** · Language: **Embedded C (Pico SDK)**
CAN controller: **MCP2515** (SPI) · CAN transceiver: **TJA1050**

## 1. System block diagram

```mermaid
flowchart TB
    subgraph Physical["Physical machine (simulated on the bench)"]
        MotorECU[Motor ECU / peer node]
        SensorECU[Sensor ECU]
    end

    subgraph Bus["CAN bus — 500 kbit/s, 120Ω terminated both ends"]
        CANH[[CANH / CANL]]
    end

    subgraph Node["Industrial CAN Node (this project)"]
        direction TB
        App[Application layer\nnode state machine]
        Svc[Services\nheartbeat / telemetry / diagnostics / fault manager / watchdog]
        Mgr[CAN Manager\nRX dispatch, TX queue, bus-off detection]
        Drv[MCP2515 Driver\nregisters, bit timing, filters, TX/RX buffers]
        SPI[SPI Driver]
        MCU[(RP2350 GPIO / ADC / IRQ)]
    end

    Transceiver[TJA1050 transceiver]

    MotorECU <--> CANH
    SensorECU <--> CANH
    CANH <--> Transceiver
    Transceiver <--> Drv
    App --> Svc --> Mgr --> Drv --> SPI --> MCU
    MCU -. IRQ (INT pin) .-> Mgr
```

## 2. Software layering (strict downward dependency)

```mermaid
flowchart TB
    A[app/application.c\nnode state machine, GPIO/LED/button, main loop] --> B
    subgraph B[Services]
        B1[heartbeat]
        B2[telemetry]
        B3[fault_manager]
        B4[watchdog]
    end
    B --> C[can/can_manager.c\nRX dispatch · TX queue · bus-off]
    C --> D[can/can_diagnostics.c]
    C --> E[can/can_protocol.c\nencode/decode, pure functions]
    C --> F[drivers/mcp2515.c\nregister-level driver]
    F --> G[drivers/spi.c\nRP2350 SPI0 HAL]
```

Each layer only calls into the layer(s) directly below it — `can_protocol.c`
has **zero** hardware dependencies, which is what lets `tests/test_can_protocol.c`
run on a laptop with no Pico SDK at all.

## 3. CAN receive flow (interrupt-driven, ISR kept short)

```mermaid
sequenceDiagram
    participant Bus as CAN Bus
    participant PHY as TJA1050
    participant MCP as MCP2515
    participant IRQ as RP2350 GPIO IRQ
    participant Loop as Main loop (can_manager_poll)
    participant App as Application / Services

    Bus->>PHY: differential CANH/CANL signal
    PHY->>MCP: RXCAN
    MCP->>MCP: store frame in RXB0/RXB1, set CANINTF.RXnIF
    MCP-->>IRQ: INT pin asserted (open-drain, active low)
    IRQ->>IRQ: mcp2515_irq_handler() sets s_irq_flag = true (no SPI here)
    Loop->>MCP: SPI read (mcp2515_receive)
    MCP-->>Loop: SIDH/SIDL/EID/DLC/data
    Loop->>MCP: clear CANINTF.RXnIF
    Loop->>App: on_rx_frame(frame) dispatch by CAN ID
```

The ISR **never** performs SPI transactions — SPI is far too slow/non-deterministic
to run inside interrupt context on a shared bus. It only raises a flag; all
actual register access happens from `can_manager_poll()` in the cooperative
main loop.

## 4. CAN transmit flow

```mermaid
flowchart LR
    A[Service wants to send\ne.g. heartbeat_poll] --> B[can_protocol_encode_*]
    B --> C[can_manager_send]
    C --> D{mcp2515_send_any\nTXB0 free?}
    D -- yes --> E[Load SIDH/SIDL/EID/DLC/data\ninto TXBn via SPI WRITE]
    D -- no, try TXB1/TXB2 --> D
    E --> F[SPI RTS instruction]
    F --> G[MCP2515 arbitrates and\ntransmits on CANH/CANL]
    D -- all 3 busy --> H[MCP2515_ERR_TX_BUSY\nstats.tx_failures++]
```

## 5. Node state machine

```mermaid
stateDiagram-v2
    [*] --> BOOT
    BOOT --> INIT
    INIT --> OPERATIONAL: CAN + services initialised
    OPERATIONAL --> DEGRADED: fault raised (non bus-off)
    DEGRADED --> OPERATIONAL: all faults cleared
    DEGRADED --> FAULT: bus-off detected
    OPERATIONAL --> FAULT: bus-off detected
    FAULT --> RECOVERY: bus-off cleared by mcp2515_recover_bus_off()
    RECOVERY --> OPERATIONAL: no faults remain
    RECOVERY --> DEGRADED: non-critical faults remain
    RECOVERY --> FAULT: bus-off recurs
```

Implemented in `src/app/application.c::update_state_machine()`, driven every
loop iteration by `can_manager_is_bus_off()` and `fault_manager_has_faults()`.

## 6. Bus-off detection & recovery

```mermaid
flowchart TD
    A[fault_manager_poll] --> B{can_manager_is_bus_off?}
    B -- no --> A
    B -- yes, first time --> C[latch FAULT_BUS_OFF\nschedule recovery in 200ms]
    C --> D{now >= next_attempt?}
    D -- no --> D
    D -- yes --> E[can_manager_recover\nre-init MCP2515 + request NORMAL mode]
    E --> F{still bus-off?}
    F -- no --> G[clear FAULT_BUS_OFF\ntransmit fault-cleared frame]
    F -- yes --> H[double backoff, capped 5s\nschedule next attempt]
    H --> D
```

This mirrors the datasheet's bus-off recovery requirement (128 occurrences
of 11 consecutive recessive bits) by simply re-arming the controller and
letting the hardware re-synchronise once the underlying bus fault (e.g. a
disconnected node, a short) is gone — with an exponential backoff so a
*persistent* fault doesn't spin the MCU re-initialising the SPI bus forever.

## 7. Watchdogs (two independent layers)

| Layer | What it watches | Timeout | Action on expiry |
|---|---|---|---|
| CAN peer watchdog (`services/watchdog.c`) | Last time a `0x100`/`0x200` frame was seen from the peer | 500 ms (`TELEMETRY_TIMEOUT_MS`) | `FAULT_CAN_TIMEOUT` raised → state machine moves to `DEGRADED` |
| RP2350 hardware watchdog | Firmware liveness (fed once per main-loop iteration) | 2000 ms | MCU hard reset — recovers from a genuine firmware lock-up (e.g. SPI wedged) |

## 8. Hardware wiring summary

See `docs/HARDWARE.md` for the full pin table, crystal note and two-node
bus topology (120 Ω termination at each end, none in the middle).
