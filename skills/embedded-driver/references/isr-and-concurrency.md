# Interrupts and Concurrency

> Load for ISRs, threaded IRQs, RTOS tasks, callbacks, shared state, or lock review.

## Establish the calling context first

For every entry point, record who calls it and in which context:

| Context | Main constraints |
|---|---|
| Hard ISR | no sleeping/blocking; bounded work; platform ISR-safe APIs only |
| Deferred ISR/bottom half | depends on RTOS/kernel primitive; do not assume process context |
| Threaded IRQ | kernel thread semantics; may sleep only where its API contract permits |
| RTOS task / kernel process context | blocking allowed only when the caller and lock state permit it |
| Timer/callback | inherits the timer/callback implementation context, which must be verified |

A function callable from both ISR and task contexts must select APIs by context or be split into separate entry points. Do not infer context from the function name alone.

## Interrupt handler structure

A typical handler:

1. reads the device status and determines whether this device caused the event;
2. captures data/status into storage owned by the ISR or an ISR-safe queue;
3. acknowledges/masks the source according to the reference manual;
4. disables further device events if the deferred handler requires quiescing;
5. notifies deferred work using the platform's ISR-safe operation.

The order of acknowledge, data capture, and masking is hardware-specific. Avoid a universal "clear last" or "clear first" rule.

Move parsing, blocking bus transactions, file/network operations, formatted logging, and unbounded loops out of hard interrupt context. Verify floating-point/register-context rules for the exact RTOS port rather than banning or allowing floating point generically.

## RTOS ISR APIs and scheduler notification

FreeRTOS ports commonly provide ISR-specific API variants and a wake-up/yield notification mechanism. Use the exact port's documented `FromISR` API, pass its wake flag correctly, and request a context switch using that port's required pattern. Do not copy a port-specific macro into another RTOS.

Other RTOS kernels have different ISR constraints. Zephyr, ThreadX, and vendor kernels must be checked against their own documentation; a FreeRTOS function name is not a portable abstraction.

## `volatile`, atomicity, and memory ordering are different

- `volatile` requires accesses to be emitted under the language rules; it does not create a critical section or make read-modify-write atomic.
- An atomic object prevents a data race only for operations covered by its atomic contract. Compound operations still require an appropriate atomic operation or lock.
- Atomicity alone does not prove publication ordering between a data buffer and its ready flag.
- On multiple cores, interrupt masking on one core is not mutual exclusion with the other cores.

For C/C++, use atomics with an intentional memory order and verify lock-free/ISR suitability where required. For simple RTOS critical sections, copy the minimum state and process it after leaving the critical section.

For multi-field state, protect the complete invariant together. A separate atomic variable for each field does not make the group consistent.

## Safe ISR-to-worker data transfer

Do not let an ISR overwrite a buffer while a worker is parsing it. Use one of these explicit ownership designs:

- an ISR-safe queue that copies the complete frame before notification;
- a pool whose ownership transfers from free → ISR filling → queued → worker → free;
- a single-producer/single-consumer ring with correct publication ordering and an overflow policy.

A shared `length` plus `volatile` buffer is not a queue. If the queue is full, return or record a defined overrun condition without blocking in the ISR.

## Locks, critical sections, and callbacks

- Define a global lock order and review every path that acquires multiple locks.
- Keep critical sections bounded; do not perform logging, parsing, blocking calls, or external callbacks inside them.
- Use IRQ-safe lock variants when the same lock is shared with interrupt context.
- Check whether mutex priority inheritance is enabled and appropriate; do not assume all RTOS synchronization objects provide it.
- Copy callback pointer and event data under the lock if needed, then release the lock before invoking external code unless its contract explicitly allows locked callbacks.
- Do not replace a race with a deadlock by holding a non-recursive mutex while calling back into the same module.

## Teardown and callback lifetime

Before destroying state referenced by asynchronous work:

1. stop the hardware/event source;
2. prevent new callbacks/work from being queued;
3. synchronize with the active handler and cancel/flush deferred work;
4. unregister callbacks using their platform contract;
5. release the state.

Masking a local interrupt flag does not by itself guarantee that another core has left the handler.

## Review questions

1. Is the exact context known for every function and callback?
2. Are all RTOS/kernel calls valid in that context, including wake-up handling?
3. Does shared state have both atomicity and the required publication ordering?
4. Can a producer overwrite data still owned by a consumer?
5. Are lock order, IRQ-safe locking, callback reentrancy, and priority inheritance addressed?
6. Does teardown wait for every asynchronous user before freeing state?

## Authoritative references

- FreeRTOS kernel documentation and ISR API guidance: <https://www.freertos.org/Documentation/02-Kernel/01-About-the-FreeRTOS-kernel>
- Zephyr kernel services: <https://docs.zephyrproject.org/latest/kernel/services/>
- Linux IRQ subsystem: <https://docs.kernel.org/core-api/irq/index.html>
- Linux `volatile` guidance: <https://docs.kernel.org/process/volatile-considered-harmful.html>
