// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023-2024, Linaro Limited
 *
 * Based on the Linux phy-qcom-snps-eusb2.c driver
 */

#include <clk.h>
#include <clk-uclass.h>
#include <dm.h>
#include <dm/device_compat.h>
#include <dm/devres.h>
#include <generic-phy.h>
#include <malloc.h>
#include <reset.h>
#include <power/regulator.h>

#include <asm/io.h>
#include <asm/gpio.h>
#include <linux/bitops.h>
#include <linux/bitfield.h>
#include <linux/clk-provider.h>
#include <linux/delay.h>

#define USB_PHY_UTMI_CTRL0		(0x3c)
#define SLEEPM				BIT(0)
#define OPMODE_MASK			GENMASK(4, 3)
#define OPMODE_NONDRIVING		BIT(3)

#define USB_PHY_UTMI_CTRL5		(0x50)
#define POR				BIT(1)

#define USB_PHY_HS_PHY_CTRL_COMMON0	(0x54)
#define PHY_ENABLE			BIT(0)
#define SIDDQ_SEL			BIT(1)
#define SIDDQ				BIT(2)
#define RETENABLEN			BIT(3)
#define FSEL_MASK			GENMASK(6, 4)
#define FSEL_19_2_MHZ_VAL		(0x0)
#define FSEL_38_4_MHZ_VAL		(0x4)

#define USB_PHY_CFG_CTRL_1		(0x58)
#define PHY_CFG_PLL_CPBIAS_CNTRL_MASK	GENMASK(7, 1)

#define USB_PHY_CFG_CTRL_2		(0x5c)
#define PHY_CFG_PLL_FB_DIV_7_0_MASK	GENMASK(7, 0)
#define DIV_7_0_19_2_MHZ_VAL		(0x90)
#define DIV_7_0_38_4_MHZ_VAL		(0xc8)

#define USB_PHY_CFG_CTRL_3		(0x60)
#define PHY_CFG_PLL_FB_DIV_11_8_MASK	GENMASK(3, 0)
#define DIV_11_8_19_2_MHZ_VAL		(0x1)
#define DIV_11_8_38_4_MHZ_VAL		(0x0)

#define PHY_CFG_PLL_REF_DIV		GENMASK(7, 4)
#define PLL_REF_DIV_VAL			(0x0)

#define USB_PHY_HS_PHY_CTRL2		(0x64)
#define VBUSVLDEXT0			BIT(0)
#define USB2_SUSPEND_N			BIT(2)
#define USB2_SUSPEND_N_SEL		BIT(3)
#define VBUS_DET_EXT_SEL		BIT(4)

#define USB_PHY_CFG_CTRL_4		(0x68)
#define PHY_CFG_PLL_GMP_CNTRL_MASK	GENMASK(1, 0)
#define PHY_CFG_PLL_INT_CNTRL_MASK	GENMASK(7, 2)

#define USB_PHY_CFG_CTRL_5		(0x6c)
#define PHY_CFG_PLL_PROP_CNTRL_MASK	GENMASK(4, 0)
#define PHY_CFG_PLL_VREF_TUNE_MASK	GENMASK(7, 6)

#define USB_PHY_CFG_CTRL_6		(0x70)
#define PHY_CFG_PLL_VCO_CNTRL_MASK	GENMASK(2, 0)

#define USB_PHY_CFG_CTRL_7		(0x74)

#define USB_PHY_CFG_CTRL_8		(0x78)
#define PHY_CFG_TX_FSLS_VREF_TUNE_MASK	GENMASK(1, 0)
#define PHY_CFG_TX_FSLS_VREG_BYPASS	BIT(2)
#define PHY_CFG_TX_HS_VREF_TUNE_MASK	GENMASK(5, 3)
#define PHY_CFG_TX_HS_XV_TUNE_MASK	GENMASK(7, 6)

#define USB_PHY_CFG_CTRL_9		(0x7c)
#define PHY_CFG_TX_PREEMP_TUNE_MASK	GENMASK(2, 0)
#define PHY_CFG_TX_RES_TUNE_MASK	GENMASK(4, 3)
#define PHY_CFG_TX_RISE_TUNE_MASK	GENMASK(6, 5)
#define PHY_CFG_RCAL_BYPASS		BIT(7)

#define USB_PHY_CFG_CTRL_10		(0x80)

#define USB_PHY_CFG0			(0x94)
#define DATAPATH_CTRL_OVERRIDE_EN	BIT(0)
#define CMN_CTRL_OVERRIDE_EN		BIT(1)

#define UTMI_PHY_CMN_CTRL0		(0x98)
#define TESTBURNIN			BIT(6)

#define USB_PHY_FSEL_SEL		(0xb8)
#define FSEL_SEL			BIT(0)

#define USB_PHY_APB_ACCESS_CMD		(0x130)
#define RW_ACCESS			BIT(0)
#define APB_START_CMD			BIT(1)
#define APB_LOGIC_RESET			BIT(2)

#define USB_PHY_APB_ACCESS_STATUS	(0x134)
#define ACCESS_DONE			BIT(0)
#define TIMED_OUT			BIT(1)
#define ACCESS_ERROR			BIT(2)
#define ACCESS_IN_PROGRESS		BIT(3)

#define USB_PHY_APB_ADDRESS		(0x138)
#define APB_REG_ADDR_MASK		GENMASK(7, 0)

#define USB_PHY_APB_WRDATA_LSB		(0x13c)
#define APB_REG_WRDATA_7_0_MASK		GENMASK(3, 0)

#define USB_PHY_APB_WRDATA_MSB		(0x140)
#define APB_REG_WRDATA_15_8_MASK	GENMASK(7, 4)

#define USB_PHY_APB_RDDATA_LSB		(0x144)
#define APB_REG_RDDATA_7_0_MASK		GENMASK(3, 0)

#define USB_PHY_APB_RDDATA_MSB		(0x148)
#define APB_REG_RDDATA_15_8_MASK	GENMASK(7, 4)


/* SM8750 m31 eUSB2 PHY (Linux phy-qcom-m31-eusb2.c) */
#define USB_PHY_CFG1			(0x154)
#define PLL_EN				BIT(0)
#define USB_PHY_XCFGI_39_32		(0x16c)
#define HSTX_PE				GENMASK(3, 2)
#define USB_PHY_XCFGI_71_64		(0x17c)
#define HSTX_SWING			GENMASK(3, 0)
#define USB_PHY_XCFGI_31_24		(0x168)
#define HSTX_SLEW			GENMASK(2, 0)
#define USB_PHY_XCFGI_7_0		(0x15c)
#define PLL_LOCK_TIME			GENMASK(1, 0)
#define M31_FSEL_38_4_MHZ_VAL		0x6

struct m31_phy_tbl_entry {
	u32 off;
	u32 mask;
	u32 val;
};

static int m31_write_readback(void __iomem *base, u32 off, u32 mask, u32 val)
{
	u32 want = val << __ffs(mask);
	u32 tmp = readl(base + off);

	tmp &= ~mask;
	tmp |= want;
	writel(tmp, base + off);
	tmp = readl(base + off) & mask;
	if (tmp != want) {
		printf("EUSB2DBG WRFAIL off=%03x mask=%08x want=%08x got=%08x\n",
		       off, mask, want, tmp);
		return -EINVAL;
	}
	return 0;
}

static int m31_write_sequence(void __iomem *base,
			      const struct m31_phy_tbl_entry *tbl, int num)
{
	int i, ret;

	for (i = 0; i < num; i++, tbl++) {
		ret = m31_write_readback(base, tbl->off, tbl->mask, tbl->val);
		if (ret)
			return ret;
	}
	return 0;
}

struct qcom_snps_eusb2_phy_priv {
	void __iomem *base;
	struct clk *ref_clk;
	struct reset_ctl_bulk resets;
	struct udevice *vdd;
	struct udevice *vdda12;
};

static void qcom_snps_eusb2_hsphy_write_mask(void __iomem *base, u32 offset,
					     u32 mask, u32 val)
{
	u32 reg;

	reg = readl_relaxed(base + offset);
	reg &= ~mask;
	reg |= val & mask;
	writel_relaxed(reg, base + offset);

	/* Ensure above write is completed */
	readl_relaxed(base + offset);
}

static void qcom_eusb2_default_parameters(struct qcom_snps_eusb2_phy_priv *qcom_snps_eusb2)
{
	/* default parameters: tx pre-emphasis */
	qcom_snps_eusb2_hsphy_write_mask(qcom_snps_eusb2->base, USB_PHY_CFG_CTRL_9,
					 PHY_CFG_TX_PREEMP_TUNE_MASK,
					 FIELD_PREP(PHY_CFG_TX_PREEMP_TUNE_MASK, 0));

	/* tx rise/fall time */
	qcom_snps_eusb2_hsphy_write_mask(qcom_snps_eusb2->base, USB_PHY_CFG_CTRL_9,
					 PHY_CFG_TX_RISE_TUNE_MASK,
					 FIELD_PREP(PHY_CFG_TX_RISE_TUNE_MASK, 0x2));

	/* source impedance adjustment */
	qcom_snps_eusb2_hsphy_write_mask(qcom_snps_eusb2->base, USB_PHY_CFG_CTRL_9,
					 PHY_CFG_TX_RES_TUNE_MASK,
					 FIELD_PREP(PHY_CFG_TX_RES_TUNE_MASK, 0x1));

	/* dc voltage level adjustement */
	qcom_snps_eusb2_hsphy_write_mask(qcom_snps_eusb2->base, USB_PHY_CFG_CTRL_8,
					 PHY_CFG_TX_HS_VREF_TUNE_MASK,
					 FIELD_PREP(PHY_CFG_TX_HS_VREF_TUNE_MASK, 0x3));

	/* transmitter HS crossover adjustement */
	qcom_snps_eusb2_hsphy_write_mask(qcom_snps_eusb2->base, USB_PHY_CFG_CTRL_8,
					 PHY_CFG_TX_HS_XV_TUNE_MASK,
					 FIELD_PREP(PHY_CFG_TX_HS_XV_TUNE_MASK, 0x0));
}

static int qcom_eusb2_ref_clk_init(struct qcom_snps_eusb2_phy_priv *qcom_snps_eusb2)
{
	unsigned long ref_clk_freq = clk_get_rate(qcom_snps_eusb2->ref_clk);

	switch (ref_clk_freq) {
	case 19200000:
		qcom_snps_eusb2_hsphy_write_mask(qcom_snps_eusb2->base, USB_PHY_HS_PHY_CTRL_COMMON0,
						 FSEL_MASK,
						 FIELD_PREP(FSEL_MASK, FSEL_19_2_MHZ_VAL));

		qcom_snps_eusb2_hsphy_write_mask(qcom_snps_eusb2->base, USB_PHY_CFG_CTRL_2,
						 PHY_CFG_PLL_FB_DIV_7_0_MASK,
						 DIV_7_0_19_2_MHZ_VAL);

		qcom_snps_eusb2_hsphy_write_mask(qcom_snps_eusb2->base, USB_PHY_CFG_CTRL_3,
						 PHY_CFG_PLL_FB_DIV_11_8_MASK,
						 DIV_11_8_19_2_MHZ_VAL);
		break;

	case 38400000:
		qcom_snps_eusb2_hsphy_write_mask(qcom_snps_eusb2->base, USB_PHY_HS_PHY_CTRL_COMMON0,
						 FSEL_MASK,
						 FIELD_PREP(FSEL_MASK, FSEL_38_4_MHZ_VAL));

		qcom_snps_eusb2_hsphy_write_mask(qcom_snps_eusb2->base, USB_PHY_CFG_CTRL_2,
						 PHY_CFG_PLL_FB_DIV_7_0_MASK,
						 DIV_7_0_38_4_MHZ_VAL);

		qcom_snps_eusb2_hsphy_write_mask(qcom_snps_eusb2->base, USB_PHY_CFG_CTRL_3,
						 PHY_CFG_PLL_FB_DIV_11_8_MASK,
						 DIV_11_8_38_4_MHZ_VAL);
		break;

	default:
		printf("%s: unsupported ref_clk_freq:%lu\n", __func__, ref_clk_freq);
		return -EINVAL;
	}

	qcom_snps_eusb2_hsphy_write_mask(qcom_snps_eusb2->base, USB_PHY_CFG_CTRL_3,
					 PHY_CFG_PLL_REF_DIV, PLL_REF_DIV_VAL);

	return 0;
}

static int qcom_snps_eusb2_usb_init(struct phy *phy)
{
	struct qcom_snps_eusb2_phy_priv *priv = dev_get_priv(phy->dev);
	void __iomem *base = priv->base;
	int ret;

	static const struct m31_phy_tbl_entry setup[] = {
		{ USB_PHY_CFG0, CMN_CTRL_OVERRIDE_EN, 1 },
		{ USB_PHY_UTMI_CTRL5, POR, 1 },
		{ USB_PHY_HS_PHY_CTRL_COMMON0, PHY_ENABLE, 1 },
		{ USB_PHY_CFG1, PLL_EN, 0 },
		{ USB_PHY_FSEL_SEL, FSEL_SEL, 1 },
	};
	static const struct m31_phy_tbl_entry override[] = {
		{ USB_PHY_XCFGI_39_32, HSTX_PE, 0 },
		{ USB_PHY_XCFGI_71_64, HSTX_SWING, 7 },
		{ USB_PHY_XCFGI_31_24, HSTX_SLEW, 0 },
		{ USB_PHY_XCFGI_7_0, PLL_LOCK_TIME, 0 },
	};
	static const struct m31_phy_tbl_entry reset_seq[] = {
		{ USB_PHY_HS_PHY_CTRL2, USB2_SUSPEND_N_SEL, 1 },
		{ USB_PHY_HS_PHY_CTRL2, USB2_SUSPEND_N, 1 },
		{ USB_PHY_UTMI_CTRL0, SLEEPM, 1 },
		{ USB_PHY_HS_PHY_CTRL_COMMON0, SIDDQ_SEL, 1 },
		{ USB_PHY_HS_PHY_CTRL_COMMON0, SIDDQ, 0 },
		{ USB_PHY_UTMI_CTRL5, POR, 0 },
		{ USB_PHY_HS_PHY_CTRL2, USB2_SUSPEND_N_SEL, 0 },
		{ USB_PHY_CFG0, CMN_CTRL_OVERRIDE_EN, 0 },
	};

	ret = m31_write_sequence(base, setup, ARRAY_SIZE(setup));
	if (ret)
		return ret;
	ret = m31_write_readback(base, USB_PHY_HS_PHY_CTRL_COMMON0, FSEL_MASK,
				 M31_FSEL_38_4_MHZ_VAL);
	if (ret)
		return ret;
	ret = m31_write_sequence(base, override, ARRAY_SIZE(override));
	if (ret)
		return ret;
	ret = m31_write_sequence(base, reset_seq, ARRAY_SIZE(reset_seq));
	if (ret)
		return ret;

	printf("EUSB2DBG m31 init ok common0=%08x cfg0=%08x\n",
	       readl(base + 0x54), readl(base + 0x94));
	return 0;
}

static int qcom_snps_eusb2_phy_power_on(struct phy *phy)
{
	struct qcom_snps_eusb2_phy_priv *qcom_snps_eusb2 = dev_get_priv(phy->dev);
	int ret;

	/* TODO Repeater */

	printf("EUSB2DBG power_on: base=%p vdd=%p vdda12=%p\n",
	       qcom_snps_eusb2->base, qcom_snps_eusb2->vdd,
	       qcom_snps_eusb2->vdda12);
	ret = regulator_set_enable(qcom_snps_eusb2->vdd, true);
	printf("EUSB2DBG vdd on=%d\n", ret);
	ret = regulator_set_enable(qcom_snps_eusb2->vdda12, true);
	printf("EUSB2DBG vdda12 on=%d\n", ret);

	/*
	 * PTN3222 eUSB2->USB2 redriver.  Its DT node sits under I2C5, whose
	 * GENI controller does not probe in U-Boot, so drive the repeater
	 * directly from its ofnode: supplies + reset GPIO are all the Linux
	 * driver does (no I2C register writes needed).
	 */
	{
		ofnode rnode = ofnode_parse_phandle(dev_ofnode(phy->dev),
						   "phys", 0);

		printf("EUSB2DBG repeater node=%s\n",
		       ofnode_valid(rnode) ? "ok" : "missing");
		if (ofnode_valid(rnode)) {
			int i;
			const char *supplies[] = { "vdd3v3-supply",
						  "vdd1v8-supply" };

			for (i = 0; i < 2; i++) {
				ofnode snode = ofnode_parse_phandle(rnode,
								supplies[i], 0);
				struct udevice *rdev = NULL;
				int rret = -EINVAL;

				if (ofnode_valid(snode))
					rret = uclass_get_device_by_ofnode(
						UCLASS_REGULATOR, snode, &rdev);
				printf("EUSB2DBG rptr %s dev=%d\n",
				       supplies[i], rret);
				if (!rret)
					regulator_set_enable(rdev, true);
			}
			{
				struct gpio_desc rreset;
				int rret = gpio_request_by_name_nodev(
					rnode, "reset-gpios", 0, &rreset,
					GPIOD_IS_OUT);

				printf("EUSB2DBG rptr reset=%d\n", rret);
				if (!rret) {
					udelay(1000);
					/* GPIO_ACTIVE_LOW: 0 = out of reset */
					dm_gpio_set_value(&rreset, 0);
					printf("EUSB2DBG rptr deasserted\n");
				}
			}
		}
	}

	clk_prepare_enable(qcom_snps_eusb2->ref_clk);
	printf("EUSB2DBG after clk: tcsr_usb2=%08x\n", readl(0xf204008 + 0x2000));

	reset_assert_bulk(&qcom_snps_eusb2->resets);
	udelay(5);
	ret = reset_deassert_bulk(&qcom_snps_eusb2->resets);
	printf("EUSB2DBG after reset: %d\n", ret);
	if (ret)
		return ret;

	ret = qcom_snps_eusb2_usb_init(phy);
	printf("EUSB2DBG after usb_init: %d common0=%08x cfg0=%08x\n", ret,
	       readl(qcom_snps_eusb2->base + 0x54),
	       readl(qcom_snps_eusb2->base + 0x94));
	if (ret)
		return ret;

	return 0;
}

static int qcom_snps_eusb2_phy_power_off(struct phy *phy)
{
	struct qcom_snps_eusb2_phy_priv *qcom_snps_eusb2 = dev_get_priv(phy->dev);

	reset_assert_bulk(&qcom_snps_eusb2->resets);
	clk_disable_unprepare(qcom_snps_eusb2->ref_clk);

	return 0;
}

static int qcom_snps_eusb2_phy_probe(struct udevice *dev)
{
	struct qcom_snps_eusb2_phy_priv *qcom_snps_eusb2 = dev_get_priv(dev);
	int ret;

	qcom_snps_eusb2->base = (void __iomem *)dev_read_addr(dev);
	if (IS_ERR(qcom_snps_eusb2->base))
		return PTR_ERR(qcom_snps_eusb2->base);

	qcom_snps_eusb2->ref_clk = devm_clk_get(dev, "ref");
	if (IS_ERR(qcom_snps_eusb2->ref_clk)) {
		ret = PTR_ERR(qcom_snps_eusb2->ref_clk);
		printf("%s: failed to get ref clk %d\n", __func__, ret);
		return ret;
	}

	ret = reset_get_bulk(dev, &qcom_snps_eusb2->resets);
	if (ret < 0) {
		printf("failed to get resets, ret = %d\n", ret);
		return ret;
	}

	/* The PHY is powered by two LDOs; U-Boot's stub driver omitted them. */
	ret = device_get_supply_regulator(dev, "vdd-supply",
					  &qcom_snps_eusb2->vdd);
	printf("EUSB2DBG probe vdd=%d\n", ret);
	ret = device_get_supply_regulator(dev, "vdda12-supply",
					  &qcom_snps_eusb2->vdda12);
	printf("EUSB2DBG probe vdda12=%d\n", ret);

	return 0;
}

static struct phy_ops qcom_snps_eusb2_phy_ops = {
	.power_on = qcom_snps_eusb2_phy_power_on,
	.power_off = qcom_snps_eusb2_phy_power_off,
};

static const struct udevice_id qcom_snps_eusb2_phy_ids[] = {
	{
		.compatible = "qcom,sm8550-snps-eusb2-phy",
	},
	{
		.compatible = "qcom,sm8750-m31-eusb2-phy",
	},
	{}
};

U_BOOT_DRIVER(qcom_usb_qcom_snps_eusb2) = {
	.name = "qcom-snps-eusb2-hsphy",
	.id = UCLASS_PHY,
	.of_match = qcom_snps_eusb2_phy_ids,
	.ops = &qcom_snps_eusb2_phy_ops,
	.probe = qcom_snps_eusb2_phy_probe,
	.priv_auto = sizeof(struct qcom_snps_eusb2_phy_priv),
};
