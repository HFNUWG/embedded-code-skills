# Linux Kernel Driver Contract

> Load for Linux kernel modules, platform drivers, Device Tree, character devices, MMIO, IRQ, ioctl, suspend, or remove paths.

## Match the target kernel before using an API

Kernel internal APIs and callback signatures change over time. Read the target tree's headers, `Documentation/`, subsystem drivers, and build configuration. Treat community snippets and Linux Device Drivers examples as historical guidance, not proof of a current signature.

Do not invent Device Tree properties, addresses, interrupt specifiers, or `compatible` strings. Use the binding schema, board DTS, firmware documentation, and hardware description.

## Prefer an existing subsystem over a new device-node interface

Before creating a character device or custom ioctl interface, check whether the device belongs in an established subsystem such as IIO, input, hwmon, RTC, regulator, GPIO, SPI, network, media, or another target-provided framework.

A custom interface needs a concrete reason: functionality absent from the subsystem, a required existing ABI, or a project constraint. Reuse subsystem locking, power management, and userspace conventions where available.

## `probe()` and managed resources

- Check every acquisition and propagate its error. Preserve `-EPROBE_DEFER` and other meaningful errors instead of collapsing them.
- Use `devm_*` where its lifetime and release order match the device contract. Managed resources are released on probe failure and driver detach according to devres rules.
- Do not manually free the same managed resource on the normal path; use explicit devres release APIs only when early release is required.
- Do not mix manual and managed ownership of the same object.
- Automatic resource release does not automatically stop device IRQ generation, DMA, queued work, timers, or users of exported child objects.

### Probe review sequence

Trace the code in this order:

1. private state allocation and initialization;
2. firmware property parsing and validation;
3. clocks, regulators, resets, pin state, and power domains;
4. MMIO region acquisition/mapping;
5. DMA/channel and buffer setup;
6. IRQ registration and deferred-work initialization;
7. registration with a subsystem or userspace interface;
8. hardware enable.

The actual hardware order must follow the target documentation. The review sequence exists to ensure that every published interface sees fully initialized state and every failure path has valid ownership.

## Remove, suspend, and shutdown

Define a teardown path appropriate to the target kernel and subsystem:

1. Reject new operations and unregister interfaces that can create new work when the subsystem requires it.
2. Mask device interrupt sources and stop new DMA/transactions.
3. Free/synchronize IRQs as required, cancel or flush workers and timers, and wait for ongoing operations.
4. Disable clocks/power only after consumers and hardware activity stop.
5. Let managed resources release in their documented order; perform manual cleanup only for resources still owned manually.

Check suspend/resume separately. Runtime PM and system suspend can race with IRQ, ioctl, work, and remove paths. Use the subsystem's PM helpers and locking rather than adding an unsynchronized `suspended` flag.

## MMIO and ordering

- Store mappings as `void __iomem *` and access them with the correct-width `read*`/`write*` helpers.
- Choose normal versus `_relaxed` accessors from required ordering. Add `dma_rmb()`, `dma_wmb()`, `smp_*`, or other barriers only for a documented ordering requirement.
- Use `BIT()`, `GENMASK()`, `FIELD_GET()`, and `FIELD_PREP()` with correct operand types where available; validate field values before writing.
- Return `IRQ_NONE` when a shared interrupt was not caused by this device; acknowledge only the status bits handled.
- Never directly dereference an MMIO mapping or cast it to a packed C structure.

## Interrupt context and deferred work

- Hard IRQ handlers cannot sleep. Do not use sleeping locks, blocking bus transactions, or allocation flags that permit sleep in that context.
- Use a threaded IRQ when the main handler needs to sleep and the device/subsystem supports threaded handling.
- Use workqueues or subsystem-specific deferred work for process-context work. Do not copy old tasklet-based examples into new code without checking current kernel guidance.
- Protect shared state with the appropriate spinlock/mutex/atomic/refcount mechanism. A lock used in hard IRQ context must follow the IRQ-save/locking rules of the target.
- Ensure `dev_id` and all state passed to an IRQ remain valid until the IRQ is freed and synchronized.

## Userspace boundary

- Annotate userspace pointers with `__user`; never directly dereference them or pass them to ordinary `memcpy`.
- Use `copy_to_user()`/`copy_from_user()` or the subsystem's dedicated helpers. These functions return the number of bytes not copied; handle that contract rather than treating them as boolean success values.
- Validate lengths and arithmetic before allocation/copy. Do not silently truncate a control request and then report full success.
- For ioctl, validate command, direction, and size; return `-ENOTTY` for unknown commands unless the subsystem specifies another convention. Implement compatibility handling when the ABI requires it.
- Do not log untrusted user data as a format string or assume a userspace buffer is NUL-terminated.
- Define partial-read/write, EOF, nonblocking, and interrupted-wait semantics consistently with `file_operations` and the subsystem.

## DMA

Use the kernel DMA API and a `struct device` with the correct DMA mask:

- use coherent allocation for memory continuously shared according to its contract;
- use streaming mappings and the correct direction for transient transfers;
- map before device access and unmap after completion;
- use `dma_sync_single_for_cpu()` / `dma_sync_single_for_device()` for reusable streaming mappings as required;
- program the returned DMA address, not the CPU virtual or physical address;
- check mapping errors with the DMA API and handle failure without leaving the device active.

See the official DMA HOWTO for ownership, cache, address, and synchronization rules.

## Verification

Run only checks supported by the target environment and report exact results:

- build against the target kernel tree and configuration;
- inspect compiler diagnostics and use available sparse/smatch checks;
- exercise probe failure, deferred probe, open/read/write/ioctl error paths, remove, suspend/resume, and repeated bind/unbind;
- use lockdep, KASAN, KCSAN, UBSAN, fault injection, and debug DMA options when supported by the kernel/configuration;
- inspect IRQ counts, DMA errors, and hardware state on the target;
- validate Device Tree against the matching schema/tooling.

A successful host build is not evidence of on-target interrupt, DMA, timing, or power-management correctness.

## Review questions

1. Was the correct subsystem chosen, or is a custom ABI being introduced without justification?
2. Do API signatures and Device Tree properties match the target tree?
3. Is every error preserved and every resource owned by exactly one cleanup mechanism?
4. Can IRQ, DMA, worker, timer, userspace, or PM activity outlive the private state?
5. Are MMIO, barriers, IRQ return values, user copies, and ioctl commands used according to their contracts?
6. Which build/runtime/hardware checks were actually executed?

## Authoritative references

- Driver API index: <https://docs.kernel.org/driver-api/index.html>
- Managed device resources: <https://docs.kernel.org/driver-api/driver-model/devres.html>
- Device I/O and barriers: <https://docs.kernel.org/driver-api/device-io.html>
- IRQ subsystem: <https://docs.kernel.org/core-api/irq/index.html>
- DMA mapping HOWTO: <https://docs.kernel.org/core-api/dma-api-howto.html>
- ioctl guidance: <https://docs.kernel.org/driver-api/ioctl.html>
- Device Tree bindings: <https://docs.kernel.org/devicetree/bindings/>
- Kernel development process and tools: <https://docs.kernel.org/process/>
