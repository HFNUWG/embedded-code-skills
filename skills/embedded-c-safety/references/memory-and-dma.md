# Memory and DMA

> Companion to `SKILL.md` Pass 3. Load when reviewing buffer allocation, DMA transfers, cache handling, or zero-copy pipelines.

## Allocation policy

| Context | Preferred | Acceptable | Avoid |
|---|---|---|---|
| Boot / init | static or one-time heap | pool | — |
| Per-frame hot path | static buffer or pool | caller-provided buffer | `malloc` every frame |
| ISR | pre-allocated only | lock-free pool | any heap call |
| Variable-size messages | pool with size classes | `malloc` with bound | unbounded `realloc` |

The defect to look for is allocation **inside a loop or per-frame function** with no matching free, or with a free that only runs on the happy path.

## Size checks before copy

Never trust a length that comes from outside the function.

```c
/* Bad: caller controls len, buffer is fixed. */
void fill(uint8_t *dst, const uint8_t *src, size_t len) {
    memcpy(dst, src, len);
}

/* Good: the callee validates against its own capacity. */
int fill(uint8_t *dst, size_t cap, const uint8_t *src, size_t len) {
    if (len > cap) return -EINVAL;
    memcpy(dst, src, len);
    return 0;
}
```

Pass the capacity alongside the pointer. A pointer without a size is an incomplete interface.

## Alignment

DMA engines usually require the buffer base and sometimes the length to be aligned. Check the SoC reference manual for the exact requirement (commonly 4, 16, 32, or 64 bytes).

```c
/* Static aligned buffer: alignment is known at compile time. */
static uint8_t g_dma_buf[DMA_BUF_SIZE] __attribute__((aligned(64)));

/* Dynamic: allocate aligned, not malloc + manual fixup. */
void *buf = aligned_alloc(64, size);
```

Two defects to flag:

1. A DMA buffer allocated with plain `malloc` and assumed aligned.
2. A buffer whose length is not a multiple of the alignment when the hardware requires it.

## Cache coherency (the 1-in-1000 bug)

On cores with data cache, the CPU and DMA engine can disagree about memory contents. The rules:

| Direction | Who writes | Who reads | Required action |
|---|---|---|---|
| CPU → DMA | CPU | DMA | **flush** (clean) the cache before starting DMA |
| DMA → CPU | DMA | CPU | **invalidate** the cache before reading |
| Both | both | both | use non-cacheable memory, or flush and invalidate around each phase |

```c
/* CPU produces data, DMA sends it. */
fill_frame(g_dma_buf, len);
dcache_flush(g_dma_buf, len);          /* without this, DMA may send stale bytes */
dma_start(g_dma_buf, len);

/* DMA receives data, CPU consumes it. */
dma_wait_done();
dcache_invalidate(g_dma_buf, len);     /* without this, CPU may read stale bytes */
parse_frame(g_dma_buf, len);
```

A missing invalidate often passes tests and fails intermittently on real hardware. Flag it as **Critical** whenever DMA writes to a buffer that the CPU later reads without an invalidate.

## Zero-copy buffer ownership

When a buffer is passed between stages without copying, define ownership explicitly:

```c
/* Ownership states: FREE -> FILLING -> READY -> PROCESSING -> FREE */
typedef enum { BUF_FREE, BUF_FILLING, BUF_READY, BUF_PROCESSING } buf_state_t;
```

Rules:

1. Exactly one stage may write a buffer at a time.
2. A buffer is returned to the pool exactly once, on every path including errors.
3. The producer must not reuse a buffer until the consumer returns it.
4. Document the state machine next to the buffer definition.

## Struct layout and padding

For memory-mapped registers and on-wire formats, never assume the compiler packs fields.

```c
/* Bad: compiler may insert padding. */
struct frame_hdr {
    uint8_t  type;
    uint32_t length;   /* 3 bytes of padding after type on most ABIs */
    uint16_t crc;
};

/* Good: explicit packing plus static assertion. */
struct __attribute__((packed)) frame_hdr {
    uint8_t  type;
    uint32_t length;
    uint16_t crc;
};
_Static_assert(sizeof(struct frame_hdr) == 7, "frame_hdr must be 7 bytes");
```

## Review questions

1. Is anything allocated in a loop or per-frame path?
2. Does every copy validate the destination capacity first?
3. Is DMA memory aligned as the SoC requires?
4. Is the cache flushed before DMA transmit and invalidated after DMA receive?
5. Is buffer ownership unambiguous, and is the buffer returned exactly once?
6. Are on-wire and register structs packed with a size assertion?
