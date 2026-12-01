# Error Handling and Rollback

> Companion to `SKILL.md` Pass 4. Load when reviewing return-value handling, initialization sequences, or failure recovery.

## Check every fallible call

In embedded code, silently ignoring a return value turns a recoverable error into a field failure.

```c
/* Bad */
i2c_write(bus, addr, reg, val);

/* Good */
int rc = i2c_write(bus, addr, reg, val);
if (rc < 0) {
    log_warn("i2c write failed: %d", rc);
    return rc;
}
```

Apply this to HAL calls, `read`/`write`/`ioctl`, SDK functions, and anything documented as returning an error code.

## Preserve the original error code

Collapsing distinct failures into `-1` destroys the information needed to debug the field.

```c
/* Bad */
if (open_dev() < 0) return -1;
if (init_dev() < 0) return -1;

/* Good */
int rc = open_dev();
if (rc < 0) return rc;
rc = init_dev();
if (rc < 0) return rc;
```

## Rollback partial initialization

Initialization that acquires several resources must undo what it already did when a later step fails.

```c
int subsystem_init(subsystem_t *s) {
    int rc;

    rc = clk_enable(s->clk_id);
    if (rc < 0) return rc;

    rc = gpio_config(s->pin, GPIO_OUT);
    if (rc < 0) goto undo_clk;

    rc = dma_alloc(&s->dma, s->dma_size);
    if (rc < 0) goto undo_gpio;

    return 0;

undo_gpio:
    gpio_reset(s->pin);
undo_clk:
    clk_disable(s->clk_id);
    return rc;
}
```

Checklist:

1. Every failure label rolls back exactly the steps already completed.
2. Labels are ordered from the deepest to the shallowest.
3. The deinit function can safely run after a failed init (idempotent or state-guarded).

## Deinit must tolerate a partially initialized object

```c
/* Bad: reads a field that init never reached. */
void subsystem_deinit(subsystem_t *s) {
    dma_free(s->dma);          /* s->dma may be uninitialized garbage */
    clk_disable(s->clk_id);
}

/* Good: zero the struct at init entry, guard each release. */
int subsystem_init(subsystem_t *s) {
    memset(s, 0, sizeof(*s));
    ...
}

void subsystem_deinit(subsystem_t *s) {
    if (s->dma) dma_free(s->dma);
    if (s->clk_id) clk_disable(s->clk_id);
}
```

## Log once, at the boundary

Logging at every layer floods the console and hides the root cause.

| Layer | Action |
|---|---|
| Driver | return the error code, no log |
| Service | add context (device id, operation), return |
| Application / boundary | log once with the full chain |

## Timeouts and retries

1. Every wait on hardware must have a timeout. A bare `while (!ready)` is a hang waiting to happen.
2. Retries need a bound and a delay; infinite retry loops hide a permanent fault.
3. After the final retry, report the last error, not a generic one.

```c
/* Bad */
while (!(reg_read(STATUS) & READY)) { }

/* Good */
for (int i = 0; i < RETRY_MAX; ++i) {
    if (reg_read(STATUS) & READY) return 0;
    delay_ms(RETRY_DELAY_MS);
}
return -ETIMEDOUT;
```

## Error codes in C++

- Prefer `std::error_code` or a project error enum over raw `-1`.
- Do not throw across an ISR or a C callback boundary.
- In no-exceptions builds (`-fno-exceptions`), treat construction as fallible: provide an `init()` returning an error, or a factory returning `std::optional` / a status object.

## Review questions

1. Is any fallible call's return value ignored?
2. Are distinct errors collapsed into one code?
3. Does partial init roll back cleanly?
4. Is deinit safe after a failed init?
5. Is every hardware wait bounded by a timeout?
6. Is logging done once at the boundary rather than at every layer?
