/*
 * File: good_cleanup.c
 * Purpose: demonstrate explicit ownership, reverse rollback, preserved errors,
 * and idempotent teardown without treating a numeric resource ID as a sentinel.
 * Contract: target functions use negative errors and accept the supplied sizes.
 */

#include <errno.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

extern int clk_enable(uint32_t id);
extern void clk_disable(uint32_t id);
extern int i2c_read(uint32_t bus, uint8_t addr, uint8_t *buf, size_t length);
extern int dma_alloc(void **out, size_t size);
extern void dma_free(void *memory);

typedef struct {
    uint32_t clock_id;
    void *dma;
    bool clock_enabled;
    bool dma_allocated;
} sensor_t;

/*
 * Read directly into caller-owned storage.
 * No temporary allocation exists, and both NULL and capacity are validated at
 * the public boundary before the target bus operation changes hardware state.
 */
int sensor_read(uint32_t bus, uint8_t addr, uint8_t *destination,
                size_t capacity, size_t length)
{
    if ((destination == NULL) || (length > capacity))
        return -EINVAL;

    return i2c_read(bus, addr, destination, length);
}

/*
 * Initialize a sensor and preserve configuration before clearing runtime state.
 * Acquisition flags describe completed steps even when a valid clock ID is zero.
 */
int sensor_init(sensor_t *sensor, uint32_t clock_id, size_t dma_size)
{
    if (sensor == NULL)
        return -EINVAL;

    memset(sensor, 0, sizeof(*sensor));
    sensor->clock_id = clock_id;

    int rc = clk_enable(clock_id);
    if (rc < 0)
        return rc;
    sensor->clock_enabled = true;

    rc = dma_alloc(&sensor->dma, dma_size);
    if (rc < 0) {
        clk_disable(clock_id);
        sensor->clock_enabled = false;
        return rc;
    }
    sensor->dma_allocated = true;

    return 0;
}

/*
 * Stop and release one instance.
 * This minimal example has no active IRQ/DMA transaction; a real driver must
 * quiesce those users before this release sequence.
 */
void sensor_deinit(sensor_t *sensor)
{
    if (sensor == NULL)
        return;

    if (sensor->dma_allocated) {
        dma_free(sensor->dma);
        sensor->dma = NULL;
        sensor->dma_allocated = false;
    }

    if (sensor->clock_enabled) {
        clk_disable(sensor->clock_id);
        sensor->clock_enabled = false;
    }
}
