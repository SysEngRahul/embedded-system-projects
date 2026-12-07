# Interview Notes

Talking points this project is designed to let you answer *concretely*,
with a specific file/line to point to rather than a general statement.

## "Walk me through the architecture"

Layered, strictly downward-dependent (see `ARCHITECTURE.md` §2):
`application` → `services` (heartbeat/telemetry/fault/watchdog) →
`can_manager` → `can_protocol` (pure) + `mcp2515` driver → `spi` HAL.
`can_protocol.c` has zero hardware dependency, which is exactly why it's
the one thing that's trivially unit-testable on a laptop
(`tests/test_can_protocol.c`).

## "Why MCP2515 over an MCU with integrated CAN?"

Deliberate choice for this portfolio piece: it forces implementing SPI
transactions, register-level bit-timing configuration, acceptance
filters/masks, and interrupt-driven buffer management by hand, rather than
calling a vendor HAL's `can_send()`. In a real production design with an
MCU that has integrated CAN, you'd use that instead and skip the SPI hop -
worth saying explicitly so it doesn't sound like you don't know the
trade-off.

## "Why does the ISR only set a flag?"

SPI transactions are slow and not safely re-entrant against a second
interrupt firing mid-transaction. See `docs/MCP2515.md` §4 and
`can_manager.c`'s `mcp2515_irq_handler()`. This is a standard
"defer to main loop" pattern, and it's also why `can_manager_poll()` must
be called frequently and cheaply from the main loop rather than gated
behind anything blocking.

## "How do you handle a bus-off condition?"

`fault_manager_poll()` watches `can_manager_is_bus_off()` (backed by
`EFLG.TXBO`), latches `FAULT_BUS_OFF`, and retries
`mcp2515_recover_bus_off()` on an exponential backoff (200ms → capped at
5s) rather than spinning tight. See `ARCHITECTURE.md` §6 for the diagram
and `tests/test_fault_manager.c` for the timing being asserted, not just
described.

## "What's the difference between the CAN controller and the transceiver?"

MCP2515 understands the CAN *protocol* (arbitration, ACK, CRC, error
counters) and talks to the MCU over SPI. TJA1050 is purely a physical-layer
part: it converts the MCP2515's single-ended TXCAN/RXCAN into the
differential CANH/CANL pair the bus actually carries, and does the reverse
on receive. Swapping the transceiver (e.g. for a different voltage rail or
a currently-supported part, since TJA1050 is EOL) never touches a line of
firmware; swapping the controller would.

## "How would you extend this to N nodes instead of 2?"

The protocol already carries `node_id` in every relevant frame (heartbeat
byte 0, fault byte 1) specifically so it scales past two nodes without
changing CAN IDs - see the note at the top of `docs/CAN_PROTOCOL.md`. What
would need to change: the CAN peer watchdog currently assumes "silence on
`0x200`/`0x100` from anyone" means a problem; with N nodes you'd track
per-`node_id` last-seen timestamps instead of one global timer.

## "What would you do differently for a production version?"

- Select a currently-supported CAN transceiver (TJA1050 is EOL - see
  `docs/HARDWARE.md` §2) chosen for the actual voltage rail, EMC and fault
  protection requirements.
- Prefer an MCU with integrated CAN if register-level SPI/driver work
  isn't itself the point of the exercise.
- Move from a fixed 500 kbit/s bench assumption to something that verifies
  the configured bit timing against the actual bus (e.g. a bus-off/error
  count sanity check right after `mcp2515_set_mode(NORMAL)`).
- Add CRC/authentication on the control-command path (`0x400`) before
  trusting a `STOP`/`RUN`/setpoint command on an actual machine - this
  bench version trusts any frame with the right ID, which is fine for a
  lab rig and not fine for anything actuating real hardware.

## Things worth admitting you'd need to double-check, not guess

- Exact CNF1/CNF2/CNF3 register values for a *non-standard* crystal
  frequency - recompute with a bit-timing calculator, don't eyeball it
  (see `docs/MCP2515.md` §3).
- Whether your specific MCP2515 breakout's power/ground pinout matches a
  generic diagram - "identify your exact module before wiring" is in
  `docs/HARDWARE.md` §2 for a reason.
