/*
 * File: bad_registers.c
 * Purpose: intentionally defective W1C acknowledgement and timeout example.
 * Defects: complementing a W1C mask can acknowledge unrelated flags, and an
 * absolute tick comparison fails when the tick counter wraps.
 * This file demonstrates defects; it is not production driver code.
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

typedef enum {
    DRIVER_OK = 0,
    DRIVER_ERR_TIMEOUT,
    DRIVER_ERR_DEVICE
} driver_status_t;

/*
 * Acknowledge receive-ready.
 * Bad: for a W1C register, every one in the complemented mask can clear a flag.
 */
void registers_bad_ack(driver_t *driver)
{
    target_status_write(driver, ~target_rx_ready_mask());
}

/*
 * Wait for receive-ready or a device error.
 * Bad: deadline addition wraps, and now > deadline is not wrap-safe ordering.
 */
driver_status_t registers_bad_wait(driver_t *driver, uint32_t timeout_ticks)
{
    uint32_t deadline = tick_now() + timeout_ticks;

    while ((target_status_read(driver) & target_rx_ready_mask()) == 0u) {
        if ((target_status_read(driver) & target_error_mask()) != 0u)
            return DRIVER_ERR_DEVICE;
        if (tick_now() > deadline)
            return DRIVER_ERR_TIMEOUT;
    }
    return DRIVER_OK;
}
