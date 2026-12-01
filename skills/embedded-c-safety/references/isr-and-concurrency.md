# ISR and Concurrency

> Companion to `SKILL.md` Pass 2. Load when reviewing interrupt handlers, callbacks, RTOS tasks, or shared state.

## What must never happen in an ISR

| Forbidden in ISR | Reason | Do instead |
|---|---|---|
| `malloc` / `free` / `new` | non-deterministic time, heap is not ISR-safe | pre-allocate, or use a lock-free pool |
| blocking mutex / semaphore wait | deadlocks if the holder is preempted | use the ISR-safe give-from-ISR variant |
| `printf` / logging to UART | blocks for milliseconds | set a flag, log from a task |
| file I/O, network calls | unbounded latency | queue the event, handle in a task |
| long loops / heavy math | starves other interrupts | capture the data, signal a worker |
| floating point (unless context is saved) | corrupts FP registers | integer math, or enable FP context save |

An ISR should do three things: read the hardware, clear the interrupt flag, wake a task.

## Minimal ISR shape

```c
/* Bad: does the work inside the interrupt. */
void UART_IRQHandler(void) {
    char buf[256];
    uart_read_blocking(buf, sizeof(buf));     /* blocks, can miss the next byte */
    parse_packet(buf);                        /* long work */
    printf("packet parsed\n");                /* blocks on UART */
}

/* Good: capture and defer. */
static volatile uint32_t g_rx_len;

void UART_IRQHandler(void) {
    g_rx_len = uart_read_isr(g_rx_buf, sizeof(g_rx_buf));
    uart_clear_irq();
    os_sem_give_from_isr(g_rx_sem);
}

void rx_task(void *arg) {
    for (;;) {
        os_sem_take(g_rx_sem, OS_WAIT_FOREVER);
        parse_packet(g_rx_buf, g_rx_len);     /* heavy work outside ISR */
    }
}
```

## volatile is not atomicity

`volatile` only prevents the compiler from caching a value in a register. It does **not** make a read-modify-write atomic.

```c
/* Bad: lost update if both the ISR and the task increment. */
volatile uint32_t g_count;
g_count++;

/* Good: critical section, or an atomic type. */
taskENTER_CRITICAL();
g_count++;
taskEXIT_CRITICAL();
```

For multi-byte values shared with an ISR on a 32-bit MCU, a plain 64-bit read can be torn. Protect it or read it inside a critical section.

## Critical sections: keep them short

Rules:

1. No calls that can block inside a critical section.
2. No logging inside a critical section.
3. Copy the data out, then process outside.

```c
/* Bad: parsing inside the critical section. */
taskENTER_CRITICAL();
parse_frame(g_frame);          /* long, disables interrupts the whole time */
taskEXIT_CRITICAL();

/* Good: copy, then parse. */
frame_t local;
taskENTER_CRITICAL();
local = g_frame;
taskEXIT_CRITICAL();
parse_frame(&local);
```

## Lock ordering

With more than one mutex, define a global order and always acquire in that order. Inverting the order in any code path creates a deadlock that only appears under specific timing.

```c
/* Thread A */                 /* Thread B */
lock(&cfg_mutex);              lock(&io_mutex);
lock(&io_mutex);               lock(&cfg_mutex);   /* deadlock */
```

Document the order at the top of the module. If a path needs the opposite order, restructure so it does not hold both.

## Never call user callbacks while holding a lock

A callback may call back into the same module and self-deadlock.

```c
/* Bad */
lock();
notify(cb, event);      /* cb may call into this module */
unlock();

/* Good */
lock();
event_t ev = build_event();
unlock();
cb(ev);
```

## Priority inversion checklist

1. Does a low-priority task hold a mutex that a high-priority task needs?
2. Does the RTOS support priority inheritance for that mutex?
3. Are ISR-to-task signals using the ISR-safe API variant (`..._from_isr`)?

## Review questions

1. Which functions run in interrupt context?
2. Does any of them block or allocate?
3. Is every ISR-shared variable either volatile-plus-atomic or protected by a critical section?
4. Is any critical section longer than a few instructions?
5. Are multiple locks always acquired in the same order?
6. Are callbacks invoked outside the lock?
