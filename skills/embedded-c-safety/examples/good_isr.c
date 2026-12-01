/*
 * good_isr.c — capture in the ISR, process in a task.
 *
 * Fixes applied:
 *   1. static buffer, no heap in interrupt context
 *   2. non-blocking read
 *   3. parsing moved to a task
 *   4. logging moved to a task
 *   5. counter updated inside a critical section
 *
 * See references/isr-and-concurrency.md.
 */

#include <stdint.h>
#include <stdio.h>

extern int  uart_read_isr(uint8_t *buf, uint32_t len);
extern void uart_clear_irq(void);
extern int  parse_packet(const uint8_t *buf, uint32_t len);
extern void os_sem_give_from_isr(void *sem);
extern void os_sem_take(void *sem, uint32_t timeout);
extern void taskENTER_CRITICAL(void);
extern void taskEXIT_CRITICAL(void);

#define RX_BUF_SIZE 512

static uint8_t           g_rx_buf[RX_BUF_SIZE];  /* static, ISR-safe */
static volatile uint32_t g_rx_len;
static volatile uint32_t g_frames;
static void             *g_rx_sem;

/* Good: minimal work, no blocking, no allocation. */
void UART_IRQHandler(void) {
    g_rx_len = (uint32_t)uart_read_isr(g_rx_buf, RX_BUF_SIZE);
    uart_clear_irq();
    os_sem_give_from_isr(g_rx_sem);

    taskENTER_CRITICAL();
    g_frames++;
    taskEXIT_CRITICAL();
}

/* Worker task: all heavy work happens here, outside interrupt context. */
void rx_task(void *arg) {
    (void)arg;
    for (;;) {
        os_sem_take(g_rx_sem, 0xFFFFFFFFu);

        uint32_t len;
        taskENTER_CRITICAL();
        len = g_rx_len;
        taskEXIT_CRITICAL();

        if (len == 0 || len > RX_BUF_SIZE) {
            continue;
        }
        parse_packet(g_rx_buf, len);
        printf("frames=%u len=%u\n", (unsigned)g_frames, (unsigned)len);
    }
}
