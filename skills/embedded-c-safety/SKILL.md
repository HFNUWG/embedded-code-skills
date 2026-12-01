---
name: embedded-c-safety
description: Reviews and writes embedded C/C++ with production discipline for microcontrollers, RTOS, and embedded Linux. Use when the task involves firmware, drivers, HAL, ISR/interrupt handlers, DMA, memory leaks, handle lifetime, concurrency, or code review of embedded C/C++ files. Triggers on "嵌入式", "裸机", "中断", "驱动", "内存泄漏", "ISR", "RTOS", "DMA", "HAL", "firmware".
license: MIT
---

# Embedded C/C++ Safety

Apply this skill whenever you write, modify, or review C/C++ that runs on constrained devices or touches hardware.

The goal is not style purity. The goal is code that survives 72 hours of field operation without leaking, deadlocking, or corrupting memory.

## Review procedure

Run these four passes in order. Stop and report as soon as a pass finds a defect that can crash or leak.

### Pass 1 — Resource lifecycle

For every resource (handle, fd, mutex, buffer, DMA descriptor, tensor, socket):

1. Find its creation point. Confirm it happens **once**, not inside a loop or a per-frame function, unless the resource is intentionally short-lived.
2. Find every exit path between creation and destruction, including `return`, `goto`, `break`, and error branches.
3. Confirm each exit path releases the resource exactly once.
4. Confirm release order is the reverse of acquisition order.

Flag as **leak** when a path returns without release. Flag as **double-free** when two paths can release the same resource.

### Pass 2 — Interrupt context

For every function reachable from an ISR or a callback registered as interrupt context:

1. No blocking calls: no `malloc/free`, no mutex without ISR-safe variant, no file I/O, no `printf`, no `sleep`.
2. No long work: move processing to a deferred task/thread; the ISR should only capture data and signal.
3. Shared variables must be `volatile` and accessed atomically, or protected by a critical section.
4. No floating point unless the port explicitly saves FP context.

### Pass 3 — Memory and DMA

1. Prefer static or pool allocation. Heap allocation in a hot path is a defect unless justified in a comment.
2. Check buffer size before every copy. Never trust an externally supplied length.
3. For DMA: buffer must be aligned and cache-line safe; if the CPU writes before DMA reads, flush the cache; if DMA writes before the CPU reads, invalidate it.
4. Document buffer ownership: who may touch the buffer between submission and completion.

### Pass 4 — Error handling

1. Every call that can fail must have its return value used.
2. Partial initialization must roll back what it already acquired.
3. Propagate the original error code; do not collapse distinct failures into `-1`.
4. Log once at the boundary, not at every layer.

## Hard rules

| Rule | Why |
|---|---|
| No `malloc` in ISR or in per-frame paths | fragmentation plus non-deterministic latency |
| Every `open`/`init` has a matching `close`/`deinit` on all paths | leaks are only visible after hours |
| No `return` between acquire and release without cleanup | the most common embedded leak |
| `volatile` on every ISR-shared variable | compiler may cache it in a register |
| Check return values of `write`, `read`, `ioctl`, HAL calls | silent failures become field bugs |
| Fixed-width types (`uint32_t`, not `unsigned long`) | width differs across targets |
| No undefined behaviour: no signed overflow, no out-of-bounds, no use-after-free | optimizers exploit UB |

## Reference files

Load only what the task needs:

- `references/resource-lifecycle.md` — handle pairing, cleanup patterns, hot reload
- `references/isr-and-concurrency.md` — ISR rules, volatile, critical sections, lock ordering
- `references/memory-and-dma.md` — alignment, cache coherency, zero-copy ownership
- `references/error-handling.md` — rollback, error codes, logging boundaries

## Output format for reviews

Report findings as a table, most severe first:

| Severity | File:line | Issue | Fix |
|---|---|---|---|
| Critical | `sensor.c:42` | `tmp` leaked when `i2c_read` fails | move buffer to caller or use `goto cleanup` |

Severity levels:

- **Critical** — can crash, corrupt memory, or leak on a realistic path
- **Major** — violates a hard rule but needs specific conditions to fail
- **Minor** — portability, readability, missing comment on non-obvious logic

If no defects are found, say so explicitly and list what was checked.

## When rewriting code

Produce the smallest change that removes the defect. Do not restructure working code for style. Keep the original naming and indentation of the file. Add a one-line comment only where the fix is not self-evident.
