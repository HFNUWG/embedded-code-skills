/*
 * File: good_isr.c
 * Purpose: demonstrate bounded capture in an ISR and ownership transfer to a
 * worker through a preallocated pool and an ISR-safe queue.
 * Contract: all target functions must be implemented for the selected RTOS;
 * the queue copies no shared buffer state and instead transfers frame pointers.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A frame is owned by exactly one pool, ISR, queue, or worker at a time. */
typedef struct {
    uint8_t *data;
    size_t capacity;
    size_t length;
} rx_frame_t;

typedef struct rx_pool rx_pool_t;
typedef struct rx_queue rx_queue_t;

extern rx_frame_t *rx_pool_acquire_from_isr(rx_pool_t *pool);
extern void rx_pool_release_from_isr(rx_pool_t *pool, rx_frame_t *frame);
extern void rx_pool_release(rx_pool_t *pool, rx_frame_t *frame);
extern bool rx_queue_push_from_isr(rx_queue_t *queue, rx_frame_t *frame);
extern rx_frame_t *rx_queue_take(rx_queue_t *queue); /* Blocking task API. */
extern int uart_read_isr(uint8_t *buf, size_t capacity, size_t *length);
extern void uart_drop_rx_isr(void); /* Nonblocking drain when no frame exists. */
extern void uart_ack_rx_irq(void);
extern void rx_overrun_note_from_isr(void); /* ISR-safe drop diagnostics. */
extern int parse_packet(const uint8_t *buf, size_t length);

static rx_pool_t *g_rx_pool;
static rx_queue_t *g_rx_queue;

/*
 * Bind objects before enabling the UART interrupt. Project-specific setup must
 * publish these pointers with the synchronization required by the RTOS.
 */
void rx_driver_bind(rx_pool_t *pool, rx_queue_t *queue)
{
    g_rx_pool = pool;
    g_rx_queue = queue;
}

/*
 * Interrupt entry point.
 * On success, ownership moves pool -> ISR -> queue. On every failure, the ISR
 * returns the frame to the pool. Acknowledge ordering must match the UART manual.
 */
void UART_IRQHandler(void)
{
    rx_frame_t *frame = rx_pool_acquire_from_isr(g_rx_pool);
    if (frame == NULL) {
        uart_drop_rx_isr();
        uart_ack_rx_irq();
        rx_overrun_note_from_isr();
        return; /* Explicit drop policy; the ISR never blocks for memory. */
    }

    int rc = uart_read_isr(frame->data, frame->capacity, &frame->length);
    uart_ack_rx_irq();
    if ((rc < 0) || (frame->length > frame->capacity)) {
        rx_pool_release_from_isr(g_rx_pool, frame);
        return;
    }

    if (!rx_queue_push_from_isr(g_rx_queue, frame)) {
        rx_pool_release_from_isr(g_rx_pool, frame);
        rx_overrun_note_from_isr();
    }
}

/*
 * Worker entry point.
 * The queue owns each frame until this function receives it; parsing never
 * races a later ISR because the producer cannot reuse that frame concurrently.
 */
void rx_task(void *argument)
{
    (void)argument;

    for (;;) {
        rx_frame_t *frame = rx_queue_take(g_rx_queue);
        if (frame == NULL) {
            continue;
        }

        (void)parse_packet(frame->data, frame->length);
        rx_pool_release(g_rx_pool, frame);
    }
}
