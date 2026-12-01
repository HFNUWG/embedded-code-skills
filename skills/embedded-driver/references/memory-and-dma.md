# Memory, Buffers, and DMA

> Load for allocation, packet parsing, zero-copy buffers, alignment, cache maintenance, or DMA mapping.

## Match allocation to context and lifetime

Dynamic allocation is not inherently wrong; an allocator that sleeps, is not ISR-safe, has unbounded latency, or outlives its owner is wrong for the path.

Check:

- whether the allocator is legal in hard ISR, deferred ISR, timer, task, and process contexts;
- maximum allocation size, alignment, and failure behavior;
- every success/error/reconfiguration/teardown release path;
- fragmentation and latency requirements from the project;
- whether a pool, static buffer, caller buffer, coherent DMA buffer, or managed allocation expresses ownership more clearly.

Do not replace a heap leak with a large fixed stack buffer. Stack budgets and worst-case call paths must come from the target project.

## Validate sizes and arithmetic at boundaries

A pointer does not carry destination capacity. Pass capacity explicitly where the callee writes memory.

Before copy/allocation calculations, validate:

- external length against protocol and destination limits;
- addition and multiplication for overflow;
- offset-plus-length against the complete object size;
- signed values before conversion to unsigned sizes;
- alignment and element count after conversion.

A check such as `offset + length > size` is not sufficient when the addition can wrap. Use subtraction-based bounds checks or checked arithmetic.

For parsers, revalidate nested lengths against the remaining bytes rather than the original packet capacity.

## Alignment and representation

Obtain base/length alignment, stride, endianness, and data-width requirements from the DMA/peripheral documentation and allocator API.

- Use the platform's aligned or DMA-specific allocator; do not assume a generic allocation meets device alignment.
- If using standard C `aligned_alloc`, honor its size-versus-alignment contract and check the result.
- Do not fix up a misaligned DMA pointer by arithmetic without proving allocation size, lifetime, cache-line sharing, and the allocator contract.
- Avoid false sharing between independent DMA buffers and CPU-written metadata when the platform requires cache-line isolation.

For wire formats, prefer explicit endian-aware encode/decode helpers over overlaying packed C structures. A packed structure still has implementation, alignment, and endianness concerns. Never use a packed C structure as a portable MMIO interface.

## CPU, physical, and DMA addresses are not interchangeable

A CPU virtual address, CPU physical address, and device/bus DMA address belong to different domains. On Linux, program the DMA address returned by the DMA API; do not program a virtual address or assume physical and bus addresses are equal.

Check that the programmed address and transfer width satisfy the device's addressable range and DMA mask.

## DMA synchronization is platform- and direction-specific

Use the platform DMA API where available. Do not reduce DMA correctness to a universal pair of raw cache operations.

For a non-coherent architecture, establish:

| Phase | Required proof |
|---|---|
| Before CPU → device transfer | device mapping/ownership acquired; CPU writes visible to device; required clean/sync completed |
| Device → CPU transfer | CPU cannot access while device owns buffer; required pre-transfer and post-transfer sync/invalidate rules followed |
| Before reprogramming/reuse | transfer complete or aborted; device no longer owns buffer; ownership returned to CPU |
| Bidirectional/reused mapping | correct sync direction at every ownership transition |

Invalidating only after a device-to-CPU transfer is not a universal fix. Dirty cache lines, speculative accesses, adjacent data sharing, and the platform API can require action before DMA as well. Follow the target API rather than improvising raw cache calls.

On Linux, use coherent allocations or streaming mappings with the correct `dma_data_direction`, mapping-error checks, and `dma_sync_single_for_cpu()` / `dma_sync_single_for_device()` where required. Do not directly call architecture cache maintenance from a portable driver.

## Zero-copy ownership protocol

Document a state machine such as:

```text
FREE -> PRODUCER_OWNED -> DEVICE_OWNED -> CONSUMER_OWNED -> FREE
```

For every transition, identify:

- the synchronization operation that transfers ownership;
- who may read or write the buffer;
- what happens on completion, error, timeout, cancellation, and teardown;
- who returns the buffer exactly once;
- how a full pool/queue applies backpressure or reports overrun.

Do not recycle a buffer merely because an IRQ arrived; verify that the IRQ corresponds to that transaction and that DMA completion semantics match the buffer state.

## Review questions

1. Is every allocation legal in its calling context and bounded by project requirements?
2. Can any size calculation wrap, truncate, or exceed the remaining packet/object?
3. Are alignment, address domain, endianness, and device access width proven from target documentation?
4. Is cache/DMA synchronization correct before and after every ownership transition?
5. Can timeout, cancellation, or teardown release a buffer while the device still owns it?
6. Does every pool/queue full path report or handle data loss without blocking in an invalid context?

## Authoritative references

- Linux DMA mapping HOWTO: <https://docs.kernel.org/core-api/dma-api-howto.html>
- Linux DMA API: <https://docs.kernel.org/core-api/dma-api.html>
- Linux memory barriers: <https://docs.kernel.org/core-api/wrappers/memory-barriers.html>
- C alignment/allocation reference: <https://en.cppreference.com/w/c/memory/aligned_alloc>
