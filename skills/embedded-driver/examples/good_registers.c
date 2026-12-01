/*
 * File: good_registers.c
 * Purpose: demonstrate single-flag W1C acknowledgement and elapsed-time timeout.
 * Evidence required: target documentation must confirm W1C semantics, masks,
 * monotonic unsigned ticks, and the timeout value used by the caller.
 */

#include <stdint.h>

typedef struct {
    uint32_t unused;
} driver_t;

extern uint32_t target_status_read(driver_t *driver);
extern void target_status_write(driver_t *driver, uint32_t value);
extern uint32_t target_rx_ready_mask(void);
extern uint32_t target_error_mask(void);
extern uint32_t tick_now(void);
extern void target_cpu_relax(void);

typedef enum {
    DRIVER_OK = 0,
    DRIVER_ERR_TIMEOUT,
    DRIVER_ERR_DEVICE
} driver_status_t;

/*
 * Acknowledge only receive-ready.
 * No unrelated status bit is written, which matches the documented W1C contract.
 */
void registers_good_ack(driver_t *driver)
{
    target_status_write(driver, target_rx_ready_mask());
}

/*
 * Wait for receive-ready or a device error.
 * Unsigned subtraction preserves elapsed time across one tick wrap, provided
 * the timeout satisfies the platform counter's documented half-range rule.
 */
driver_status_t registers_good_wait(driver_t *driver, uint32_t timeout_ticks)
{
    uint32_t start = tick_now();
    uint32_t status = target_status_read(driver);

    while ((status & target_rx_ready_mask()) == 0u) {
        if ((status & target_error_mask()) != 0u)
            return DRIVER_ERR_DEVICE;
        if ((uint32_t)(tick_now() - start) >= timeout_ticks)
            return DRIVER_ERR_TIMEOUT;

        target_cpu_relax();
        status = target_status_read(driver);
    }
    return DRIVER_OK;
}
