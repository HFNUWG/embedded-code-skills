/*
 * File: good_ioctl.c
 * Purpose: demonstrate a correct Linux ioctl handler: user-copy helpers with
 * their bytes-not-copied contract, input validation before touching hardware,
 * and -ENOTTY for unknown commands.
 * Required evidence: example_target.h must define the command numbers and the
 * mode-validity rule; verify all APIs against the target kernel tree.
 */

#include <linux/errno.h>
#include <linux/fs.h>
#include <linux/ioctl.h>
#include <linux/types.h>
#include <linux/uaccess.h>

#include "example_target.h" /* Target-specific command numbers and helpers. */

extern u32 example_read_status(void);
extern void example_set_mode(u32 mode);
extern bool example_mode_valid(u32 mode);

/*
 * Good ioctl handler.
 * copy_to_user/copy_from_user return the number of bytes NOT copied, so any
 * nonzero result is a fault. The mode is validated before it reaches hardware,
 * and an unknown command is reported as unsupported.
 */
static long example_good_ioctl(struct file *filp, unsigned int cmd,
                               unsigned long arg)
{
    u32 value;

    (void)filp;
    switch (cmd) {
    case EXAMPLE_GOOD_GET_STATUS:
        value = example_read_status();
        if (copy_to_user((u32 __user *)arg, &value, sizeof(value)) != 0)
            return -EFAULT;
        return 0;
    case EXAMPLE_GOOD_SET_MODE:
        if (copy_from_user(&value, (const u32 __user *)arg, sizeof(value)) != 0)
            return -EFAULT;
        if (!example_mode_valid(value))
            return -EINVAL;
        example_set_mode(value);
        return 0;
    default:
        return -ENOTTY;
    }
}
