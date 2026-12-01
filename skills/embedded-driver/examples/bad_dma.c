/*
 * File: bad_dma.c
 * Purpose: intentionally defective DMA usage for the embedded-driver examples.
 * Defects: programs a CPU pointer as a device address, omits cache/DMA
 * synchronization, ignores completion errors, and reuses a buffer the device
 * still owns. Placeholder target_* APIs stand in for the platform DMA layer.
 * This file demonstrates defects; it is not production driver code.
 */

#include <stddef.h>
#include <stdint.h>

typedef uint64_t dma_addr_t; /* Platform-defined device/bus address width. */

typedef enum { DMA_TO_DEVICE, DMA_FROM_DEVICE } dma_dir_t;

extern int target_dma_start(dma_addr_t addr, size_t len, dma_dir_t dir);
extern int target_dma_wait_done(void);
extern void fill_frame(uint8_t *buf, size_t len);
extern int parse_frame(const uint8_t *buf, size_t len);

/*
 * Transmit one frame.
 * Bad: no mapping and no cache clean, so the device may read stale data, and a
 * CPU virtual address is cast straight into a device address.
 */
int dma_send_bad(uint8_t *buf, size_t len)
{
    fill_frame(buf, len);
    return target_dma_start((dma_addr_t)(uintptr_t)buf, len, DMA_TO_DEVICE);
}

/*
 * Receive one frame.
 * Bad: no invalidate after completion, so the CPU may read stale cache lines,
 * and the completion error is discarded before parsing.
 */
int dma_recv_bad(uint8_t *buf, size_t len)
{
    (void)target_dma_start((dma_addr_t)(uintptr_t)buf, len, DMA_FROM_DEVICE);
    (void)target_dma_wait_done();
    return parse_frame(buf, len);
}

/*
 * Reuse a receive buffer.
 * Bad: the buffer is refilled while the previous DMA transfer may still own it,
 * because completion is never awaited before reuse.
 */
int dma_recv_reuse_bad(uint8_t *buf, size_t len)
{
    (void)target_dma_start((dma_addr_t)(uintptr_t)buf, len, DMA_FROM_DEVICE);
    fill_frame(buf, len); /* Device may still be writing this buffer. */
    return parse_frame(buf, len);
}
