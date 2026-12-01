# Registers, Buses, and Hardware Timing

> Load for MMIO, peripheral initialization, I2C/SPI/UART/CAN, polling, or timeout code.

## Evidence required for hardware-specific output

Use the exact target's:

- reference manual and device datasheet;
- silicon errata;
- vendor headers and SDK/HAL implementation;
- board schematic and Device Tree/ACPI/board description where applicable;
- existing in-tree or vendor driver for the same hardware generation.

If a register attribute or timing value is not supplied, generate a named configuration placeholder and identify the missing source. Do not generalize a value from another MCU, board, or silicon revision.

## MMIO access rules

### Use the platform access contract

- Bare metal: use vendor register definitions or correctly qualified accesses plus barriers required by the architecture and peripheral.
- Linux: use `readb/readw/readl`, `writeb/writew/writel`, or the appropriate relaxed/barriered variants for `void __iomem *`; never directly dereference the mapping.
- Do not use C bit-fields as a portable representation of hardware registers or wire formats. Layout and access width are implementation-dependent.

### Verify each register's semantics before read-modify-write

Check whether fields are read-write, read-only, write-only, clear-on-read, write-one-to-clear (W1C), write-zero-to-clear (W0C), or self-clearing.

```c
/*
 * Illustrative W1C operation. STATUS_RX_READY must be defined by the target
 * header/manual. target_status_write writes only to the status register.
 */

/* Acknowledge only the receive-ready flag; do not acknowledge other flags. */
void driver_ack_rx(struct driver *drv)
{
    target_status_write(drv, STATUS_RX_READY);
}
```

For W1C, writing the complement of a flag can acknowledge every other flag whose corresponding bit becomes one. For write-only registers, use a synchronized shadow value only when the manual permits that approach.

Read-modify-write also needs concurrency analysis. Two contexts updating different fields in the same register can lose an update unless the hardware supplies atomic set/clear registers or software serializes access.

## Initialization and shutdown dependencies

Do not apply one universal initialization sequence. Build a dependency graph from the manual:

- clock and power domain availability;
- reset assertion/deassertion and required settling;
- pin mux, electrical mode, and bus pull requirements;
- peripheral configuration while enabled/disabled as required;
- clearing stale status before enabling interrupt sources;
- interrupt controller configuration and handler publication;
- DMA channel/stream mapping and data width;
- final peripheral enable.

Shutdown must reverse active dependencies and account for in-flight IRQ/DMA work. Record the manual section supporting non-obvious ordering.

## Bounded waits must handle tick wraparound

Use a monotonic time source and unsigned elapsed-time arithmetic supported by the platform:

```c
/*
 * tick_now() returns a monotonically wrapping unsigned tick counter.
 * timeout_ticks comes from the peripheral contract and board clock setup.
 */

/* Wait for a hardware flag without hanging forever or breaking at wraparound. */
int driver_wait_ready(struct driver *drv, tick_t timeout_ticks)
{
    tick_t start = tick_now();

    while ((target_status_read(drv) & STATUS_READY) == 0u) {
        if ((tick_t)(tick_now() - start) >= timeout_ticks)
            return DRIVER_ERR_TIMEOUT;
        target_cpu_relax();
    }
    return DRIVER_OK;
}
```

This pattern is valid only when the timeout is representable within the platform's unsigned half-range/wraparound rules. Follow the RTOS/kernel helper where one exists, such as the kernel's `read*_poll_timeout` family when appropriate.

After timeout, define the required recovery: stop DMA, reset the peripheral, restore pins, or propagate the error. A timeout return alone can leave hardware active.

Do not use an arbitrary loop counter as a time measurement. Compiler optimization, clock frequency, and CPU load change its duration.

## Bus-specific review

### I2C / SMBus

- Verify address width, repeated-start requirements, ACK/NACK handling, clock stretching, arbitration loss, and recovery from a stuck bus.
- Bound every wait, including clock stretching and controller completion.
- Validate transfer length against both peripheral and controller limits.
- Follow the device's register-address endianness and auto-increment rules.

### SPI

- Verify CPOL/CPHA, bit order, frame width, maximum clock, chip-select setup/hold, and full-duplex behavior from the device documentation.
- Keep chip select asserted for the complete transaction, including DMA completion, unless the protocol requires otherwise.
- Handle transmit-underflow/receive-overrun and multi-device serialization.

### UART / serial

- Derive divisor and tolerance from the actual clock tree and required baud rate.
- Handle overrun, framing, parity, break, and idle/error statuses.
- Make receive-ring ownership and overflow/drop behavior explicit.
- For RS-485 or direction-controlled links, follow transmitter-completion rather than FIFO-empty semantics before changing direction.

### CAN

- Verify nominal/data-phase timing, sample point, acceptance filtering, error-state transitions, and bus-off recovery against the controller and network requirements.
- Define queue-full and error-passive behavior rather than silently dropping frames.

## Review questions

1. Which manual/header proves every register offset, mask, value, and timing?
2. Is any register accessed with the wrong width, accessor, barrier, or clear semantics?
3. Can concurrent read-modify-write lose another field's update?
4. Can any hardware wait hang, overflow, or break when ticks wrap?
5. Does timeout/error recovery leave the peripheral and DMA in a defined state?
6. Are bus mode, transfer width, and chip-select/completion semantics documented?

## Authoritative references

- Linux device I/O and barriers: <https://docs.kernel.org/driver-api/device-io.html>
- Linux MMIO polling helpers: <https://docs.kernel.org/driver-api/device-io.html>
- Linux kernel `volatile` guidance: <https://docs.kernel.org/process/volatile-considered-harmful.html>
- Device Tree specification and bindings: <https://www.devicetree.org/> and <https://docs.kernel.org/devicetree/bindings/>
