/*
 * bad_cleanup.c — leaks and unsafe teardown.
 *
 * Defects:
 *   1. scratch buffer leaked on the i2c error path
 *   2. partial init does not roll back the clock it already enabled
 *   3. deinit frees fields that init may never have set
 *   4. error codes collapsed into -1
 *
 * See references/resource-lifecycle.md and references/error-handling.md.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern int  clk_enable(uint32_t id);
extern void clk_disable(uint32_t id);
extern int  i2c_read(uint32_t bus, uint8_t addr, uint8_t *buf, uint32_t len);
extern int  dma_alloc(void **out, uint32_t size);
extern void dma_free(void *p);

typedef struct {
    uint32_t clk_id;
    void    *dma;
} sensor_t;

/* Bad: scratch leaks when i2c_read fails. */
int sensor_read(uint32_t bus, uint8_t addr, uint8_t *dst, uint32_t len) {
    uint8_t *scratch = malloc(len);
    if (!scratch) return -1;

    if (i2c_read(bus, addr, scratch, len) < 0) {
        return -1;                    /* 1. scratch never freed */
    }
    memcpy(dst, scratch, len);
    free(scratch);
    return 0;
}

/* Bad: no rollback, struct left half-initialized. */
int sensor_init(sensor_t *s) {
    if (clk_enable(s->clk_id) < 0) return -1;
    if (dma_alloc(&s->dma, 4096) < 0) {
        return -1;                    /* 2. clock stays enabled */
    }
    return 0;
}

/* Bad: frees garbage if init failed early. */
void sensor_deinit(sensor_t *s) {
    dma_free(s->dma);                 /* 3. may be uninitialized */
    clk_disable(s->clk_id);
}
