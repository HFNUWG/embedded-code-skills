/*
 * File: good_dma.c
 * Purpose: demonstrate DMA address mapping, direction-correct synchronization,
 * completion handling, and explicit buffer ownership.
 * Contract (teaching abstraction): target_dma_map returns a device address;
 * sync_for_device runs after CPU writes and before the device reads; for a
 * device-to-CPU transfer sync_for_cpu runs after completion and before the CPU
 * reads; unmap releases the mapping. Replace with the real platform DMA API.
 */

#include <stddef.h>
#include <stdint.h>

typedef uint64_t dma_addr_t; /* Platform-defined device/bus address width. */

typedef enum { DMA_TO_DEVICE, DMA_FROM_DEVICE } dma_dir_t;

extern int target_dma_map(void *cpu_buf, size_t len, dma_dir_t dir,
                          dma_addr_t *out_addr);
extern void target_dma_sync_for_device(void *cpu_buf, size_t len, dma_dir_t dir);
extern void target_dma_sync_for_cpu(void *cpu_buf, size_t len, dma_dir_t dir);
extern void target_dma_unmap(void *cpu_buf, size_t len, dma_dir_t dir);
extern int target_dma_start(dma_addr_t addr, size_t len, dma_dir_t dir);
extern int target_dma_wait_done(void);
extern void fill_frame(uint8_t *buf, size_t len);
extern int parse_frame(const uint8_t *buf, size_t len);

/*
 * Transmit one frame.
 * CPU writes are made visible to the device before start; the device address
 * (not the CPU pointer) is programmed; the mapping is released on every path.
 */
int dma_send_good(uint8_t *buf, size_t len)
{
    dma_addr_t addr;
    int rc = target_dma_map(buf, len, DMA_TO_DEVICE, &addr);
    if (rc < 0)
        return rc;

    fill_frame(buf, len);
    target_dma_sync_for_device(buf, len, DMA_TO_DEVICE);

    rc = target_dma_start(addr, len, DMA_TO_DEVICE);
    if (rc == 0)
        rc = target_dma_wait_done();

    target_dma_unmap(buf, len, DMA_TO_DEVICE);
    return rc;
}

/*
 * Receive one frame.
 * Ownership moves CPU -> device before start and device -> CPU after completion.
 * The buffer is not touched by the CPU while the device owns it, and every
 * error path still unmaps.
 */
int dma_recv_good(uint8_t *buf, size_t len)
{
    dma_addr_t addr;
    int rc = target_dma_map(buf, len, DMA_FROM_DEVICE, &addr);
    if (rc < 0)
        return rc;

    target_dma_sync_for_device(buf, len, DMA_FROM_DEVICE);

    rc = target_dma_start(addr, len, DMA_FROM_DEVICE);
    if (rc == 0)
        rc = target_dma_wait_done();
    if (rc < 0) {
        target_dma_unmap(buf, len, DMA_FROM_DEVICE);
        return rc;
    }

    target_dma_sync_for_cpu(buf, len, DMA_FROM_DEVICE);
    rc = parse_frame(buf, len);

    target_dma_unmap(buf, len, DMA_FROM_DEVICE);
    return rc;
}
