/*
 * bad_isr.c — interrupt handler that does too much.
 *
 * Defects:
 *   1. blocking read inside the ISR
 *   2. dynamic allocation inside the ISR
 *   3. printf inside the ISR
 *   4. long parsing work inside the ISR
 *   5. shared counter incremented without a critical section
 *
 * See references/isr-and-concurrency.md.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

extern int  uart_read_blocking(uint8_t *buf, uint32_t len);
extern void uart_clear_irq(void);
extern int  parse_packet(const uint8_t *buf, uint32_t len);

volatile uint32_t g_frames;      /* incremented from both ISR and task */

/* Bad: runs everything in interrupt context. */
void UART_IRQHandler(void) {
    uint8_t *buf = malloc(512);              /* 1. heap in ISR */
    int n = uart_read_blocking(buf, 512);    /* 2. blocks */
    parse_packet(buf, (uint32_t)n);          /* 3. long work */
    printf("frame %u\n", g_frames);          /* 4. blocking stdout */
    g_frames++;                              /* 5. not atomic */
    free(buf);                               /* 6. heap free in ISR */
    uart_clear_irq();
}
