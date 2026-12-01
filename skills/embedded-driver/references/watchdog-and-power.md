# Watchdog and Low-Power Behavior

> Load for watchdog feeding, reset supervision, sleep/low-power entry, wake sources, or peripheral clock gating.

## Evidence required

Watchdog period, window bounds, clock source, sleep-mode names, wake-capable peripherals, and regulator/clock constraints all come from the target reference manual, the RTOS port, and the project's safety/availability requirements. Do not invent a timeout, a sleep mode, or a wake source. If a value is missing, emit a named configuration symbol and identify the missing source.

## Watchdog feeding rules

The watchdog exists to reset a system whose supervisory logic has stopped making progress. Feeding it incorrectly defeats that purpose.

- Feed from **one** supervisory point that can observe overall system health, not from many scattered places. Multiple feed points mask a hung task.
- Do **not** feed from an ISR or a timer callback merely because it runs periodically: a hung main loop/task can still be "kept alive" by an interrupt that keeps feeding.
- Feed only after confirming the critical tasks/loops are actually progressing (for example, each reports a heartbeat or completes its period). A blind periodic feed is not supervision.
- For a **window watchdog**, feeding too early is also a reset condition. Respect both the lower and upper window bounds from the manual.
- Account for long blocking operations (flash erase/write, bulk transfers, cryptographic operations) that can exceed the watchdog period. Either design the operation to yield/feed safely, or size the period from the documented worst-case duration — not from a guess.
- Decide and document the debug behavior: whether the watchdog halts under a debugger is chip-specific; do not assume it.
- After a watchdog reset, capture the reset cause if the hardware exposes it, so field resets are diagnosable rather than silent.

### Review questions

1. Is there exactly one feed point, and can it observe real progress of all critical work?
2. Could an ISR/timer keep feeding while the supervised logic is hung?
3. For a window watchdog, are both bounds respected?
4. Can any documented long operation exceed the period without a safe feed/yield strategy?
5. Is the reset cause recorded and reported?

## Low-power and sleep entry

Sleep is a state transition with preconditions and wake consequences, not a single instruction.

Before entering a low-power state:

1. Ensure no pending work will be lost: drain or intentionally defer queues, finish or abort in-flight bus/DMA transactions according to the peripheral contract.
2. Confirm which interrupts/events are enabled as wake sources; a pending interrupt can prevent entry, and a disabled wake source can strand the system asleep.
3. Verify the target peripheral can actually wake from the chosen mode — not every peripheral wakes from every mode.
4. Set GPIO to a defined low-leakage state where the board requires it; floating inputs can draw current.
5. Gate clocks to unused peripherals only when doing so cannot break a wake path or a retained peripheral.

After wake:

- Re-establish clocks/PLL and respect stabilization/lock time before using peripherals that depend on them.
- Restore any peripheral state that the low-power mode did not retain.
- Re-check voltage/regulator scaling: some low-power modes limit the maximum clock, so returning to full speed may require a regulator/clock sequence.

For RTOS tickless idle, follow the port's idle-hook contract; do not hand-roll sleep inside a task in a way that races the scheduler or the tick.

### Review questions

1. Can entry lose in-flight data or strand the system with no enabled wake source?
2. Does every wake source actually work from the selected mode on this target?
3. Are post-wake clock stabilization and non-retained state restored?
4. Is GPIO/peripheral leakage addressed for the board?
5. Does tickless idle use the port's documented mechanism?

## Authoritative references

- Target reference manual: watchdog, power modes, wake sources, regulator/clock constraints.
- FreeRTOS low-power / tickless idle documentation: <https://www.freertos.org/Documentation/02-Kernel/01-About-the-FreeRTOS-kernel>
- Zephyr power management: <https://docs.zephyrproject.org/latest/services/pm/>
- Linux kernel power management / runtime PM: <https://docs.kernel.org/power/>
