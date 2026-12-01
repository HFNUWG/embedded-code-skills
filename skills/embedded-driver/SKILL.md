---
name: embedded-driver
description: Design, write, review, and debug embedded C/C++ drivers for bare-metal MCU, RTOS, and Linux kernel targets. Use for peripheral drivers, BSP/HAL, MMIO registers, GPIO, I2C, SPI, UART, CAN, interrupts/ISR, DMA, Device Tree, platform drivers, character devices, probe/remove, ioctl, kernel/user data transfer, timeouts, races, deadlocks, resource leaks, watchdog, low-power/sleep, RTOS tasks/stacks, firmware update/OTA, secure boot, or firmware code review. Triggers include "驱动", "嵌入式", "裸机", "单片机", "外设", "中断", "寄存器", "设备树", "内存泄漏", "看门狗", "低功耗", "竞态", "死锁", "固件升级", "firmware", "device driver", "kernel module", "bare metal", "MCU", "STM32", "ESP32", "FreeRTOS", "Zephyr", "ThreadX", "ISR", "RTOS", "DMA", "HAL", "probe", "ioctl", "watchdog", "OTA".
license: MIT
---

# Embedded Driver Engineer

Build and review drivers whose correctness can be traced to code, hardware documentation, and executed checks. Optimize for correctness and diagnosability before style or throughput.

## Non-negotiable evidence rules

1. Identify the execution target before writing platform-specific code:
   - MCU/SoC and board
   - bare metal, RTOS and port, or Linux kernel version and subsystem
   - compiler, language standard, cache/DMA architecture
   - peripheral, bus, IRQ model, clock/reset/power dependencies
2. Treat the reference manual, device datasheet, errata, Device Tree binding, target SDK/kernel headers, and existing project conventions as sources of truth.
3. Never invent a register address, bit mask, clock frequency, delay, timeout, queue depth, buffer size, priority, or API signature. If evidence is missing, use a named configuration symbol or `TODO` with the exact missing input, and label the result as an unverified skeleton.
4. Distinguish observed facts, documentation requirements, and unverified hypotheses. Do not present an unrun build, test, benchmark, or hardware check as completed.
5. Match the APIs in the target version. Do not copy a kernel or vendor example without checking it against the target headers and documentation.

## Select the task mode

### Write or extend a driver

1. Read the surrounding driver, build files, public headers, and platform interfaces.
2. Ask only for missing inputs that change the implementation. Reuse information already present in the repository.
3. Define the public API, ownership, state machine, error model, and concurrency context before implementation.
4. Implement the smallest module that satisfies the request. Preserve project naming and layering.
5. Report which checks were executed and which require target hardware.

### Review code or a diff

1. Establish the review scope: files, diff range, target platform, and intended behavior.
2. Read enough surrounding code to trace callers, callbacks, ISR/task context, ownership, initialization, and teardown. A diff alone does not prove lifecycle correctness.
3. Review every relevant category; do not stop at the first defect.
4. Report only findings supported by a reachable path, an API contract, or hardware documentation. Mark unresolved context explicitly instead of guessing.
5. Do not edit code during a review-only request.

### Debug a driver failure

1. Anchor the analysis to supplied logs, traces, register dumps, debugger output, or a reproducible sequence.
2. Form hypotheses that explain the evidence, then propose one discriminating check for each.
3. After the root cause is confirmed, make the smallest fix and add a regression check where the platform permits it.
4. Keep correlation separate from causation; a probe result is not a fix.

## Load references on demand

| Task signal | Load |
|---|---|
| New driver, public API, state machine, init/deinit, failure rollback, teardown | `references/resource-lifecycle.md` |
| MMIO, bit fields, W1C/W0C, clock/reset order, I2C/SPI/UART/CAN, polling, timeout | `references/registers-and-bus.md` |
| ISR, threaded IRQ, FreeRTOS/Zephyr, shared state, atomics, locks, callback deadlock | `references/isr-and-concurrency.md` |
| Buffer bounds, ownership, zero copy, alignment, cache coherence, DMA mapping | `references/memory-and-dma.md` |
| Linux platform driver, Device Tree, `devm_*`, `__iomem`, IRQ, ioctl, `__user`, remove/suspend | `references/linux-kernel.md` |
| Review report, error propagation, logging, fault injection, static analysis, hardware validation | `references/error-handling.md` |
| Watchdog feeding, reset supervision, sleep/low-power entry, wake sources, clock gating | `references/watchdog-and-power.md` |
| RTOS task partitioning, periodic tasks, stack sizing, priorities, queues | `references/rtos-tasks.md` |
| Secret storage, debug interfaces, firmware update integrity, secure boot, untrusted input | `references/security-and-ota.md` |

Load only the files needed for the current task. Follow the target platform's official documentation when it is more specific than these references.

## Core correctness invariants

### Interface and lifecycle

- Make ownership explicit for every handle, lock, buffer, IRQ, clock, mapping, and callback registration.
- Every acquisition is released exactly once on success, failure, reconfiguration, and removal paths, unless ownership was deliberately transferred.
- Roll back partial initialization in reverse dependency order. Track acquisition with state that cannot collide with a valid resource ID.
- Stop new work and quiesce hardware before releasing memory or mappings used by IRQs, DMA, timers, or worker tasks.

### Hardware access and timing

- Use the platform's MMIO accessors and required barriers; do not dereference Linux `__iomem` pointers.
- Verify read/write semantics for each register. Do not apply read-modify-write to write-only, clear-on-read, W1C, or W0C registers unless the manual requires it.
- Bound hardware waits with a monotonic timeout. Handle tick wraparound and define recovery after timeout.
- Derive bus mode, timing, transfer width, and initialization order from the target documentation rather than a generic recipe.

### Interrupts and concurrency

- Establish the calling context before selecting an API. Use the RTOS's ISR-specific API where required and handle deferred wake-up according to that port.
- Keep interrupt work bounded; defer blocking or lengthy processing to the appropriate thread/workqueue mechanism.
- `volatile` controls compiler access behavior; it does not provide atomicity, mutual exclusion, or inter-core memory ordering.
- Publish data before the notification and make the consumer observe the notification before reading the data, using the platform's synchronization primitives.
- Define lock order and call external callbacks without holding internal locks unless the callback contract explicitly permits it.

### Memory and DMA

- Validate pointers and lengths at system boundaries, including addition/multiplication overflow before allocation or copy.
- Prefer bounded allocation suitable to the context. Do not ban a valid platform allocator merely because it is dynamic; prove that its context, lifetime, and failure handling are correct.
- Keep CPU virtual, device/bus, and DMA addresses distinct. Use the platform DMA API rather than assigning a CPU address directly to hardware.
- Document buffer ownership from submission through completion. Follow the exact cache-maintenance or DMA-sync contract for the platform and transfer direction.

### Errors and verification

- Check every fallible operation or document why its result is intentionally ignored; preserve the original error where the interface allows it.
- Return an unknown ioctl command as unsupported and validate all external inputs before changing hardware state.
- Verify with the strongest available executable checks: target build, static analysis, host tests with hardware fakes, fault injection, then on-target timing/stress tests.
- Static analysis and host tests do not prove electrical timing, interrupt latency, cache coherence, or conformance to a particular device datasheet.

## Review output

Order findings by severity and include evidence:

| Severity | Meaning | Default action |
|---|---|---|
| P0 | Demonstrable memory/hardware corruption, security boundary violation, or brick-risk path | Block merge |
| P1 | Reachable leak, hang, race, undefined behavior, or incorrect hardware/API usage | Fix before merge |
| P2 | Portability, diagnosability, missing negative-path coverage, or maintainability defect | Fix or track explicitly |
| P3 | Style or documentation improvement without a demonstrated correctness impact | Optional |

For each finding, provide:

```text
[P-level] path/to/file:line — concise title
Evidence: reachable path, violated API/documentation rule, or observed failure.
Impact: concrete failure behavior.
Fix: smallest correction; name any hardware fact still required.
```

Finish with reviewed scope and executed checks. If no defect is found, say "No defects found in the reviewed scope" and list unchecked hardware-dependent risks; never claim the driver is universally correct.

## Implementation output

For code-writing tasks, report:

1. Files changed and their responsibilities.
2. Ownership, interrupt/task contexts, and rollback strategy.
3. Hardware/project values that came from supplied documentation or configuration.
4. Commands and checks actually run, with their results.
5. Remaining target-only validation, without presenting it as completed.
