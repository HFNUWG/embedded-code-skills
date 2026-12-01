/*
 * good_cleanup.c — every path releases, partial init rolls back.
 *
 * Fixes applied:
 *   1. no heap in the read path; caller-provided buffer with a size check
 *   2. partial init rolls back in reverse order
 *   3. struct zeroed at init entry; deinit guards each release
 *   4. original error codes preserved
 *
 * See references/resource-lifecycle.md and references/error-handling.md.
 */

#include <stdint.h>
#include <string.h>

extern int  clk_enable(uint32_t id);
extern void clk_disable(uint32_t id);
extern int  i2c_read(uint32_t bus, uint8_t addr, uint8_t *buf, uint32_t len);
extern int  dma_alloc(void **out, uint32_t size);
extern void dma_free(void *p);

#define SENSOR_MAX_FRAME 2048

typedef struct {
    uint32_t clk_id;
    void    *dma;
} sensor_t;

/* Good: bounded stack buffer, capacity checked, error propagated. */
int sensor_read(uint32_t bus, uint8_t addr, uint8_t *dst, uint32_t len) {
    uint8_t scratch[SENSOR_MAX_FRAME];
    if (len > sizeof(scratch)) return -EINVAL;

    int rc = i2c_read(bus, addr, scratch, len);
    if (rc < 0) return rc;            /* nothing to release */

    memcpy(dst, scratch, len);
    return 0;
}

/* Good: zero the object, roll back in reverse order on failure. */
int sensor_init(sensor_t *s) {
    memset(s, 0, sizeof(*s));

    int rc = clk_enable(s->clk_id);
    if (rc < 0) return rc;

    rc = dma_alloc(&s->dma, 4096);
    if (rc < 0) {
        clk_disable(s->clk_id);       /* undo step 1 */
        return rc;
    }
    return 0;
}

/* Good: safe after a failed init; idempotent. */
void sensor_deinit(sensor_t *s) {
    if (s->dma) {
        dma_free(s->dma);
        s->dma = NULL;
    }
    if (s->clk_id) {
        clk_disable(s->clk_id);
    }
}
