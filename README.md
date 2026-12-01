# Embedded C/C++ Safety

A portable **Agent Skill** that makes AI coding assistants review and write embedded C/C++ with production discipline: resource lifecycle, ISR safety, concurrency, DMA/cache correctness, and rollback-safe error handling.

Works with Claude Code, Trae, Cursor, and any tool that loads `SKILL.md` skills.

---

## Why

Most AI-generated embedded code compiles and looks clean, then fails in the field:

- a handle created in a loop and never released → RAM creeps up until the watchdog resets the board
- a `malloc` inside an ISR → random corruption under load
- a DMA buffer shared with the CPU without cache maintenance → 1-in-1000 frames silently wrong
- an early `return` on an error path that skips cleanup → leak that only shows up after 72 hours

This skill gives the assistant a concrete review checklist and rewrite rules, so those defects are caught **before** flashing.

## What it does

| Area | What gets checked |
|---|---|
| Resource lifecycle | single init, handle pairing, cleanup on every exit path |
| ISR safety | no blocking / dynamic memory / long work in interrupt context |
| Concurrency | lock ordering, critical sections, shared state between ISR and threads |
| Memory & DMA | static allocation first, alignment, cache coherency, buffer ownership |
| Error handling | return values used, rollback on partial failure, error propagation |
| Portability | fixed-width types, no implementation-defined behaviour |

## Install

### Claude Code

```bash
git clone https://github.com/<your-name>/embedded-code-skills.git
cp -r embedded-code-skills/skills/embedded-c-safety ~/.claude/skills/
```

### Trae / Cursor (project-local)

```bash
cp -r embedded-code-skills/skills/embedded-c-safety ./.trae/skills/
```

Then ask the assistant:

> Review this STM32 driver for resource leaks and ISR safety.

The skill triggers on words like `embedded`, `firmware`, `ISR`, `RTOS`, `DMA`, `HAL`, `driver`, `memory leak`, `裸机`, `中断`, `驱动`.

## Example

**Before** (AI-generated, looks fine, leaks on error path):

```c
int sensor_read(sensor_t *s, uint8_t *buf, size_t len) {
    uint8_t *tmp = malloc(len);
    if (!tmp) return -1;
    if (i2c_read(s->bus, s->addr, tmp, len) < 0)
        return -2;              /* tmp never freed */
    memcpy(buf, tmp, len);
    free(tmp);
    return 0;
}
```

**After** (skill-driven rewrite):

```c
int sensor_read(sensor_t *s, uint8_t *buf, size_t len) {
    uint8_t tmp[SENSOR_MAX_FRAME];          /* static, no heap in hot path */
    if (len > sizeof(tmp)) return -EINVAL;
    int rc = i2c_read(s->bus, s->addr, tmp, len);
    if (rc < 0) return rc;                  /* nothing to release */
    memcpy(buf, tmp, len);
    return 0;
}
```

## Repository layout

```
skills/embedded-c-safety/
├── SKILL.md                  # trigger + rules the agent follows
├── references/
│   ├── resource-lifecycle.md # handle pairing, cleanup, hot-reload
│   ├── isr-and-concurrency.md# ISR rules, volatile, critical sections
│   ├── memory-and-dma.md     # alignment, cache, zero-copy ownership
│   └── error-handling.md     # rollback, error codes, logging
└── examples/
    ├── bad_isr.c / good_isr.c
    └── bad_cleanup.c / good_cleanup.c
```

## Design principles

1. **Checklists over prose** — the agent needs rules it can apply line by line.
2. **Bad/good pairs** — one correct example beats ten paragraphs.
3. **Tool-agnostic** — no vendor SDK required; STM32 / ESP32 / Linux / bare metal all covered.
4. **Standards-aligned** — consistent with MISRA C:2012, CERT C, and C++ Core Guidelines; specific rule IDs are cited only where unambiguous.

## License

MIT. Use it, fork it, ship it.
