# Test Plan

Three levels of testing, from cheapest/fastest to most representative of
real hardware behaviour.

## Level 1 — Host-side unit tests (no hardware, run in CI)

Location: `tests/`. Build and run:

```bash
cmake -S tests -B build-tests
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

| Test binary | Covers | Technique |
|---|---|---|
| `test_can_protocol` | Every `can_protocol_encode_*`/`decode_*` pair, including signed-temperature edge case | Pure functions, zero mocking needed |
| `test_mcp2515` | Standard-ID SIDH/SIDL bit encoding on TX, TX-busy detection, RX decode + interrupt-flag clearing, config→normal mode transition | Links the real `drivers/mcp2515.c` against `tests/mocks/spi_mock.c`, a register-level MCP2515 emulator that implements just enough of the SPI instruction set (RESET/READ/WRITE/BIT MODIFY) to make the real driver code believe it's talking to a chip |
| `test_fault_manager` | Raise-is-idempotent-per-fault, single fault frame per distinct fault, bus-off exponential backoff timing, recovery clearing the latch | Links the real `services/fault_manager.c` against `tests/mocks/can_manager_stub.c`, a scriptable fake of the CAN manager |

These three all passed at time of writing (`ctest`: `100% tests passed, 0
tests failed out of 3`), and were re-verified after every change to the
files they cover.

**What Level 1 deliberately does *not* test:** GPIO/ADC/IRQ integration,
real SPI electrical timing, real CAN bus arbitration/ACK behaviour. That's
what Levels 2-3 are for.

## Level 2 — Single-node bench test (hardware, no peer required)

1. Flash the firmware, open the USB serial console.
2. Confirm `mcp2515_init()` succeeds (fault LED does **not** fast-blink at
   boot — see `application.c::application_init()`'s retry loop).
3. Confirm periodic debug log lines (`[node N] state=OPERATIONAL ...`)
   appear every ~2s and the onboard status LED is solid on.
4. Confirm `0x100` and `0x200` frames appear on a scope/logic analyzer
   probing CANH/CANL directly at the expected 1000 ms / 100 ms cadence,
   even with no other node on the bus (a lone node can still transmit -
   arbitration/ACK just won't succeed without a second node, see Level 3).
5. Turn the potentiometer and confirm the `rpm` field in `0x200` tracks it.
6. Confirm the internal-temperature field is a plausible room-temperature
   value (roughly 20-35 °C depending on enclosure/USB self-heating).
7. Short-press the button; confirm a `0x300` PING is transmitted.
8. Long-press the button (≥1s); confirm: fault LED lights, a `0x500`
   `FAULT_OVERTEMP` frame is transmitted, node state moves to `DEGRADED`
   in both the LED blink pattern and the serial log.

## Level 3 — Two-node bus test (full integration)

Wire both nodes per `docs/HARDWARE.md` §4, build the second node with
`cmake -DNODE_ID=2 ..`, then:

| # | Scenario | Expected result |
|---|---|---|
| 1 | Power both nodes | Both settle to `OPERATIONAL` within ~1s; fault LEDs off |
| 2 | Watch bus with `tools/can_monitor.py` | See interleaved `0x100`/`0x200` frames from both node IDs at the correct periods |
| 3 | `tools/can_injector.py --channel can0 --ping` | Target node replies on `0x301` with payload `0xA5` within ~10 ms |
| 4 | `tools/can_injector.py --channel can0 --run --setpoint 3000` | Target node's `0x200.motor_state` becomes `running`; local `s_motor_setpoint_rpm` updated (visible in serial debug log) |
| 5 | Disconnect node 2's CAN wiring while node 1 keeps running | Node 1's peer watchdog expires after `TELEMETRY_TIMEOUT_MS` (500 ms); `FAULT_CAN_TIMEOUT` raised; state → `DEGRADED` |
| 6 | Reconnect node 2 | Node 1's `FAULT_CAN_TIMEOUT` does **not** auto-clear (by design - a human/diagnostic tool should acknowledge it); send `DIAG_CMD_CLEAR_ERRORS` via `can_injector.py` to clear it, confirm state returns to `OPERATIONAL` |
| 7 | Force a bus-off (e.g. briefly short CANH to CANL) | `EFLG.TXBO` sets; node transitions to `FAULT`; `can_manager_recover()` is retried with exponential backoff (200ms, 400ms, 800ms... capped at 5s) until the short is removed, then recovers automatically to `RECOVERY` → `OPERATIONAL` |
| 8 | Remove bus termination from one end | Reflections/errors increase `TEC`/`REC`; watch `DIAG_CMD_READ_ERRORS` responses for rising error-passive/warning flags before it gets bad enough to reproduce scenario 7 |
| 9 | Mismatch bitrate between the two nodes (change `BOARD_CAN_BITRATE_BPS` on only one) | Neither node can successfully exchange frames; both show rising `TEC` and eventually error-passive/bus-off - useful negative test to confirm the error counters are actually live |

## Regression policy

Any change to `include/app/can_protocol.h` (frame layout) **must** be
accompanied by an update to `tests/test_can_protocol.c` and
`docs/CAN_PROTOCOL.md` in the same change - the three are meant to never
drift apart. Any change to `drivers/mcp2515.c`'s register addresses or bit
timing tables should be re-verified against `tests/test_mcp2515.c` before
being trusted on real hardware, since a wrong address there fails silently
(you just get a byte from the wrong register, not a compile error).
