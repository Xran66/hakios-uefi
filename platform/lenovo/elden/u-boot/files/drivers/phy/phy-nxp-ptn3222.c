// SPDX-License-Identifier: GPL-2.0
/*
 * Minimal NXP PTN3222 eUSB2-to-USB2 redriver driver.
 *
 * The part needs no I2C register programming: its reset default performs
 * role/rate autonegotiation.  Linux's phy-nxp-ptn3222.c only enables the
 * two supplies and deasserts the reset GPIO -- that is all we do here.
 */
#include <dm.h>
#include <generic-phy.h>
#include <power/regulator.h>
#include <asm/gpio.h>
#include <linux/delay.h>

struct ptn3222_priv {
	struct udevice *vdd3v3;
	struct udevice *vdd1v8;
	struct gpio_desc reset;
};

static int ptn3222_power_on(struct phy *phy)
{
	struct ptn3222_priv *priv = dev_get_priv(phy->dev);
	int ret;

	ret = regulator_set_enable(priv->vdd3v3, true);
	if (ret)
		return ret;
	ret = regulator_set_enable(priv->vdd1v8, true);
	if (ret)
		return ret;
	udelay(1000);
	/* GPIO_ACTIVE_LOW in DT: value 0 = out of reset */
	ret = dm_gpio_set_value(&priv->reset, 0);
	printf("PTN3222DBG power_on: 3v3=%d 1v8=%d reset=%d\n", ret, ret, ret);
	return ret;
}

static int ptn3222_power_off(struct phy *phy)
{
	struct ptn3222_priv *priv = dev_get_priv(phy->dev);

	dm_gpio_set_value(&priv->reset, 1);
	regulator_set_enable(priv->vdd1v8, false);
	regulator_set_enable(priv->vdd3v3, false);
	return 0;
}

static struct phy_ops ptn3222_ops = {
	.power_on = ptn3222_power_on,
	.power_off = ptn3222_power_off,
};

static int ptn3222_probe(struct udevice *dev)
{
	struct ptn3222_priv *priv = dev_get_priv(dev);
	int ret;

	ret = device_get_supply_regulator(dev, "vdd3v3-supply", &priv->vdd3v3);
	if (ret)
		printf("PTN3222DBG vdd3v3 get=%d\n", ret);
	ret = device_get_supply_regulator(dev, "vdd1v8-supply", &priv->vdd1v8);
	if (ret)
		printf("PTN3222DBG vdd1v8 get=%d\n", ret);
	ret = gpio_request_by_name(dev, "reset-gpios", 0, &priv->reset,
				   GPIOD_IS_OUT);
	printf("PTN3222DBG probe: reset_gpio=%d\n", ret);
	if (!ret)
		dm_gpio_set_value(&priv->reset, 1);	/* hold in reset */
	return 0;
}

static const struct udevice_id ptn3222_ids[] = {
	{ .compatible = "nxp,ptn3222" },
	{ }
};

U_BOOT_DRIVER(ptn3222) = {
	.name		= "ptn3222",
	.id		= UCLASS_PHY,
	.of_match	= ptn3222_ids,
	.ops		= &ptn3222_ops,
	.probe		= ptn3222_probe,
	.priv_auto	= sizeof(struct ptn3222_priv),
};
