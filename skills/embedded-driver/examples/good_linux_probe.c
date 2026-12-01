/*
 * File: good_linux_probe.c
 * Purpose: demonstrate checked Linux probe flow, managed resources, MMIO
 * accessors, threaded IRQ ownership, and a devres quiesce action.
 * Required evidence: example_target.h must match the hardware manual, and all
 * APIs/signatures must be checked against the target kernel tree.
 */

#include <linux/completion.h>
#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/platform_device.h>
#include <linux/slab.h>

#include "example_target.h" /* Target-specific offsets and masks; no values here. */

struct example_priv {
    void __iomem *base;
    int irq;
    struct completion event;
};

/*
 * Mask every interrupt source used by this driver.
 * EXAMPLE_IRQ_DISABLE_ALL is defined by the target header/manual; this helper
 * does not assume that disabling IRQs also stops DMA or queued work.
 */
static void example_mask_irqs(struct example_priv *priv)
{
    writel(EXAMPLE_IRQ_DISABLE_ALL, priv->base + EXAMPLE_IRQ_DISABLE_OFFSET);
}

/*
 * Hard interrupt handler.
 * Read with the correct accessor, return IRQ_NONE for another device's event,
 * acknowledge only documented W1C bits, and defer process-context work.
 */
static irqreturn_t example_irq(int irq, void *device_id)
{
    struct example_priv *priv = device_id;
    u32 status = readl(priv->base + EXAMPLE_STATUS_OFFSET);

    (void)irq;
    if ((status & EXAMPLE_EVENT_MASK) == 0u)
        return IRQ_NONE;

    writel(status & EXAMPLE_EVENT_MASK, priv->base + EXAMPLE_ACK_OFFSET);
    return IRQ_WAKE_THREAD;
}

/*
 * Threaded interrupt handler.
 * Completion is only an example handoff; the actual worker and any sleeping
 * bus operation must follow the selected subsystem's locking and PM contract.
 */
static irqreturn_t example_irq_thread(int irq, void *device_id)
{
    struct example_priv *priv = device_id;

    (void)irq;
    complete(&priv->event);
    return IRQ_HANDLED;
}

/*
 * Quiesce the instance before devres releases its private state.
 * This action is registered after the IRQ so normal devres reverse release
 * order runs it before the managed IRQ is freed. Add DMA/work cancellation
 * required by the actual device before releasing their backing memory.
 */
static void example_stop(void *data)
{
    struct example_priv *priv = data;

    example_mask_irqs(priv);
    synchronize_irq(priv->irq);
}

/*
 * Probe one platform device.
 * No hardware event is enabled here. State and MMIO are valid before IRQ
 * registration, and every acquisition returns its original error on failure.
 */
static int example_probe(struct platform_device *pdev)
{
    struct example_priv *priv;
    int rc;

    priv = devm_kzalloc(&pdev->dev, sizeof(*priv), GFP_KERNEL);
    if (priv == NULL)
        return -ENOMEM;

    init_completion(&priv->event);

    priv->base = devm_platform_ioremap_resource(pdev, 0);
    if (IS_ERR(priv->base))
        return PTR_ERR(priv->base);

    priv->irq = platform_get_irq(pdev, 0);
    if (priv->irq < 0)
        return priv->irq;

    example_mask_irqs(priv);
    platform_set_drvdata(pdev, priv);

    rc = devm_request_threaded_irq(&pdev->dev, priv->irq, example_irq,
                                   example_irq_thread, 0,
                                   dev_name(&pdev->dev), priv);
    if (rc < 0)
        return rc;

    rc = devm_add_action_or_reset(&pdev->dev, example_stop, priv);
    if (rc < 0)
        return rc;

    return 0;
}
