/*
 * File: bad_isr.c
 * Purpose: intentionally defective ISR used by the embedded-driver examples.
 * Defects: unchecked allocation/read, blocking work, logging and parsing in
 * hard interrupt context, plus non-atomic shared-counter access.
 * This file demonstrates defects; it is not production driver code.
 */

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

extern size_t g_rx_capacity;
extern int uart_read_blocking(uint8_t *buf, size_t capacity);
extern void uart_ack_rx_irq(void);
extern int parse_packet(const uint8_t *buf, size_t length);

static uint8_t *g_shared_buf;
static size_t g_shared_length;
static volatile unsigned int g_frames;

/*
 * Interrupt entry point.
 * Bad: every failure is possible in a real interrupt path; volatile does not
 * make the shared buffer, length, or counter access atomic.
 */
void UART_IRQHandler(void)
{
    g_shared_buf = malloc(g_rx_capacity);
    if (g_shared_buf == NULL) {
        uart_ack_rx_irq();
        return;
    }

    int length = uart_read_blocking(g_shared_buf, g_rx_capacity);
    g_shared_length = (size_t)length; /* Negative errors become huge lengths. */
    parse_packet(g_shared_buf, g_shared_length);
    printf("frame=%u\n", g_frames);
    ++g_frames; /* Lost updates are possible when another context increments. */
    free(g_shared_buf);
    g_shared_buf = NULL;
    uart_ack_rx_irq();
}
