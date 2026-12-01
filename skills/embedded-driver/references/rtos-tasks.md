# RTOS Task Design, Stacks, and Queues

> Load for RTOS task partitioning, periodic tasks, stack sizing, priorities, or inter-task/ISR queues.

## Evidence required

Stack sizes, priorities, periods, queue depths, and tick rate come from the project's timing requirements, measured usage, and the RTOS port/configuration. Do not invent a stack size or priority. Where a value is unknown, measure it or emit a named configuration symbol with the missing input identified.

The API names below are FreeRTOS-flavored examples. Zephyr, ThreadX, and vendor kernels use different primitives; verify against the target RTOS before applying a name or contract.

## Task partitioning

- Split work by rate, deadline, and blocking behavior rather than putting everything in one super-loop task. A slow blocking operation should not delay a fast control loop.
- Keep ISR work minimal and defer processing to a task (see `isr-and-concurrency.md`).
- Give each task a single clear responsibility and a defined input/output contract.
- Avoid unbounded recursion and large automatic (stack) buffers in tasks; prefer static/pool storage for large data.

## Periodic tasks and deadlines

- For a fixed period, use the RTOS's absolute-delay primitive (for example FreeRTOS `vTaskDelayUntil`) rather than a relative delay that accumulates execution-time drift.
- Define what happens when a period is missed: detect it, report it, and decide whether to skip, catch up, or degrade. Do not silently let phase drift.
- Derive the period and deadline from the control/protocol requirement, not from a convenient number.
- A periodic task that blocks on an unbounded wait can miss its deadline; bound every wait.

## Stack sizing

- Do not guess stack size. Measure the high-water mark under representative worst-case load (for example FreeRTOS `uxTaskGetStackHighWaterMark`), then add a documented margin.
- Enable the port's stack-overflow checking during development (for example FreeRTOS `configCHECK_FOR_STACK_OVERFLOW`) and treat a detected overflow as a defect, not a tuning knob.
- Account for interrupt nesting and any ISR stack usage if the port uses a separate or shared interrupt stack.
- Large local arrays, deep call chains, and printf-family formatting are common stack consumers; move large buffers out of the stack.
- Re-measure after adding features; a stack that fit before a change may not fit after.

## Priorities and priority inversion

- Assign priorities from timing criticality (rate/deadline), not arbitrarily. Document the rationale.
- When a high-priority task waits on a resource held by a low-priority task, check whether the mutex provides priority inheritance and whether it is enabled; a binary semaphore generally does not.
- Avoid holding a mutex across blocking calls or long work; keep critical sections short.
- Be careful with priority assignment relative to the RTOS's own timer/daemon tasks.

## Queues and message passing

- Use bounded queues for ISR→task and task→task communication. Define the full/overflow policy explicitly (drop, overwrite-oldest, backpressure, or error) rather than blocking in an invalid context.
- From an ISR, use the RTOS's ISR-safe send/give variant and handle the wake-up/yield notification per the port.
- Decide ownership of queued data: copy-by-value into the queue, or transfer a pointer with a clear ownership protocol (see `memory-and-dma.md`). A pointer to a reused buffer is a race.
- Size queue depth from the worst-case burst and consumer rate, not from a guess.

### Review questions

1. Is work partitioned so a slow/blocking operation cannot delay a fast deadline?
2. Do periodic tasks use absolute delay and define missed-deadline behavior?
3. Are stack sizes measured with margin, and is overflow checking enabled in development?
4. Are priorities justified, and is priority inheritance handled where a mutex is shared across priorities?
5. Are queues bounded with an explicit full policy and correct ISR-safe APIs?
6. Is queued-data ownership unambiguous?

## Authoritative references

- FreeRTOS kernel documentation (tasks, queues, timers, stack checking): <https://www.freertos.org/Documentation/02-Kernel/01-About-the-FreeRTOS-kernel>
- Zephyr kernel services (threads, work queues, scheduling): <https://docs.zephyrproject.org/latest/kernel/services/>
- Target RTOS port documentation for ISR-safe APIs, tickless idle, and stack/overflow configuration.
