/*
 * File: bad_cleanup.c
 * Purpose: intentionally defective resource lifecycle example.
 * Defects: leaked scratch memory, collapsed errors, missing rollback, and
 * teardown based on an uninitialized pointer. This is not production code.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

extern int clk_enable(uint32_t id);
extern void clk_disable(uint32_t id);
extern int i2c_read(uint32_t bus, uint8_t addr, uint8_t *buf, size_t length);
extern int dma_alloc(void **out, size_t size);
extern void dma_free(void *memory);

typedef struct {
    uint32_t clock_id;
    void *dma;
} sensor_t;

/*
 * Read one sensor frame.
 * Bad: destination capacity is unknown, an I2C failure leaks scratch, and the
 * original error is replaced with an undiagnostic constant.
 */
int sensor_read(uint32_t bus, uint8_t addr, uint8_t *destination, size_t length)
{
    uint8_t *scratch = malloc(length);
    if (scratch == NULL)
        return -1;

    if (i2c_read(bus, addr, scratch, length) < 0)
        return -1;

    memcpy(destination, scratch, length);
    free(scratch);
    return 0;
}

/*
 * Initialize the sensor.
 * Bad: DMA allocation failure leaves the clock enabled and loses both errors.
 */
int sensor_init(sensor_t *sensor, uint32_t clock_id, size_t dma_size)
{
    sensor->clock_id = clock_id;
    if (clk_enable(clock_id) < 0)
        return -1;
    if (dma_alloc(&sensor->dma, dma_size) < 0)
        return -1;
    return 0;
}

/*
 * Release the sensor.
 * Bad: dma may contain indeterminate data after an early initialization error.
 */
void sensor_deinit(sensor_t *sensor)
{
    dma_free(sensor->dma);
    clk_disable(sensor->clock_id);
}
