# Driver Architecture and Resource Lifecycle

> Load for new driver design, public interfaces, initialization, rollback, reconfiguration, or teardown.

## Establish the contract before coding

Record these items in the design or in concise interface comments:

| Contract | Required decision |
|---|---|
| Caller contexts | thread, ISR, bottom half, callback, or mixed |
| Instance ownership | caller, device core, RTOS object, or library |
| Configuration ownership | copied, referenced read-only, or caller-retained |
| State transitions | uninitialized, configured, active, stopping, failed |
| Concurrency | lock/atomic/critical-section policy and lock order |
| I/O ownership | producer, DMA engine, consumer, and return path for each buffer |
| Error model | platform error codes, recovery behavior, logging boundary |

Do not impose a naming convention or abstraction layer on an existing project. Read its neighboring drivers and follow the established pattern.

## Minimal driver boundaries

A reusable driver normally separates:

- public operations and opaque instance state;
- board/RTOS/Linux integration from peripheral register logic;
- configuration data from mutable runtime state;
- interrupt capture from blocking protocol or application work.

This is a dependency rule, not a requirement to create extra files. Keep a small driver small when the project already does so.

## Acquisition must be represented by unambiguous state

Do not use a valid numeric resource ID as an "unused" sentinel. Zero can be a valid GPIO, clock, IRQ, channel, or minor number depending on the platform.

For manual resource management, use either:

- a boolean/state flag for each acquired resource; or
- a cleanup label reached only after the corresponding acquisition succeeded.

For C++, use RAII wrappers with deleted copying or correctly implemented move semantics. Do not throw through an ISR or a C callback boundary.

## Rollback in reverse dependency order

```c
/*
 * Example pattern only: the externally supplied operations return a negative
 * status on failure. Resource names and dependencies must match the target.
 */

/* Initialize one instance and undo only the steps that completed. */
int driver_init(struct driver *drv, const struct driver_config *cfg)
{
    int rc;

    drv->clock_enabled = false;
    drv->dma_allocated = false;
    drv->irq_registered = false;

    rc = target_clock_enable(cfg->clock);
    if (rc < 0)
        return rc;
    drv->clock_enabled = true;

    rc = target_dma_allocate(&drv->dma, cfg->dma_size);
    if (rc < 0)
        goto undo_clock;
    drv->dma_allocated = true;

    rc = target_irq_register(cfg->irq, driver_isr, drv);
    if (rc < 0)
        goto undo_dma;
    drv->irq_registered = true;

    return 0;

undo_dma:
    target_dma_free(&drv->dma);
    drv->dma_allocated = false;
undo_clock:
    target_clock_disable(cfg->clock);
    drv->clock_enabled = false;
    return rc;
}
```

The example deliberately tracks acquisition separately from numeric identifiers. Use `devm_*` or another managed-resource facility where the platform contract makes it safer, but still stop active hardware and asynchronous work explicitly when required.

## Teardown is a sequence, not a free-list

Before releasing resources:

1. Prevent new callers from starting work.
2. Mask/disable the device's interrupt and stop new DMA requests as required by the hardware.
3. Synchronize with IRQ handlers, workers, timers, and completions that can still reference the instance.
4. Drain or cancel outstanding transactions using the platform API.
5. Release resources in reverse dependency order.
6. Leave the object in a state where repeated teardown is safe if the public contract requires it.

Disabling an interrupt source and freeing an IRQ are not interchangeable. Freeing an IRQ does not necessarily stop DMA or a worker already queued.

## Safe replacement and hot reconfiguration

- Construct and validate the replacement before disrupting the active instance.
- Use a synchronization mechanism that protects both pointer/state publication and object lifetime; a single pointer assignment is not a lifetime protocol.
- Ensure active readers have finished before destroying the old instance. Use the project's refcount, read-side critical section, or quiescing mechanism.
- On failure, leave the original configuration active and return the original error.

## Review questions

1. Can every acquisition be paired with exactly one release on every reachable path?
2. Can a valid numeric ID be mistaken for "not acquired"?
3. Does rollback release only completed steps, in reverse dependency order?
4. Can an ISR, DMA engine, timer, callback, or worker access the object after teardown begins?
5. Does replacement protect both publication and the old object's lifetime?
6. Does the implementation match the target's managed-resource ordering rather than assuming automatic cleanup solves quiescing?
