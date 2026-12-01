/*
 * File: bad_linux_probe.c
 * Purpose: intentionally defective Linux platform-driver fragment.
 * Defects: unchecked resource errors, direct MMIO dereference, unconditional
 * IRQ_HANDLED, ignored IRQ registration, and no hardware quiesce action.
 * Match every API against the target kernel; this file is not production code.
 */

#include <linux/interrupt.h>
#include <linux/io.h>
#include <linux/platform_device.h>
#include <linux/slab.h>

#include "example_target.h" /* Target-specific offsets and masks. */

struct bad_priv {
    void __iomem *base;
    int irq;
};

/*
 * Hard interrupt handler.
 * Bad: claims every shared IRQ, dereferences __iomem directly, and cannot
 * return IRQ_NONE when another device raised the shared line.
 */
static irqreturn_t bad_irq(int irq, void *device_id)
{
    struct bad_priv *priv = device_id;
    u32 status = *(volatile u32 *)(priv->base + EXAMPLE_STATUS_OFFSET);

    (void)irq;
    (void)status;
    return IRQ_HANDLED;
}

/*
 * Probe entry point.
 * Bad: each failure can produce a crash, leak, invalid mapping access, or an
 * incorrectly registered interrupt. No failure value reaches the caller.
 */
static int bad_probe(struct platform_device *pdev)
{
    struct bad_priv *priv = devm_kzalloc(&pdev->dev, sizeof(*priv), GFP_KERNEL);
    struct resource *resource = platform_get_resource(pdev, IORESOURCE_MEM, 0);

    priv->base = devm_ioremap_resource(&pdev->dev, resource);
    priv->irq = platform_get_irq(pdev, 0);
    (void)request_irq(priv->irq, bad_irq, 0, dev_name(&pdev->dev), priv);
    platform_set_drvdata(pdev, priv);
    return 0;
}
