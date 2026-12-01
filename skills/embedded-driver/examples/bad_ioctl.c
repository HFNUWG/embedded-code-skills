/*
 * File: bad_ioctl.c
 * Purpose: intentionally defective Linux ioctl handler for the examples.
 * Defects: dereferences/copies a __user pointer with ordinary memcpy, returns
 * success for an unknown command, and applies an unvalidated mode value.
 * Match every API against the target kernel; this file is not production code.
 */

#include <linux/fs.h>
#include <linux/ioctl.h>
#include <linux/types.h>
#include <linux/uaccess.h>

#include "example_target.h" /* Target-specific command numbers and helpers. */

extern u32 example_read_status(void);
extern void example_set_mode(u32 mode);

/*
 * Bad ioctl handler.
 * memcpy on a user pointer bypasses the user/kernel boundary; an unknown command
 * returns 0 (success); the mode is written to hardware without validation.
 */
static long example_bad_ioctl(struct file *filp, unsigned int cmd,
                              unsigned long arg)
{
    u32 value;

    (void)filp;
    switch (cmd) {
    case EXAMPLE_BAD_GET_STATUS:
        value = example_read_status();
        memcpy((void *)arg, &value, sizeof(value));
        return 0;
    case EXAMPLE_BAD_SET_MODE:
        memcpy(&value, (void *)arg, sizeof(value));
        example_set_mode(value);
        return 0;
    default:
        return 0;
    }
}
