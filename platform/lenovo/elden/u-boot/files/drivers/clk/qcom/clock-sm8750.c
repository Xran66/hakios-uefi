// SPDX-License-Identifier: BSD-3-Clause
/*
 * Clock driver for Qualcomm SM8750 (GCC and TCSR CC).
 *
 * Minimal U-Boot port: only the clocks, resets and GDSCs that the UFS and
 * USB (DWC3 + QMP combo PHY + eUSB2 PHY) drivers use are described. The
 * register offsets, reset map, GDSC map and frequency tables are taken
 * from the Linux gcc-sm8750.c and tcsrcc-sm8750.c drivers.
 */

#include <clk-uclass.h>
#include <dm.h>
#include <linux/delay.h>
#include <errno.h>
#include <asm/io.h>
#include <linux/bug.h>
#include <linux/bitops.h>
#include <dt-bindings/clock/qcom,sm8750-gcc.h>
#include <dt-bindings/clock/qcom,sm8750-tcsr.h>

#include "clock-qcom.h"

/* On-board TCXO */
#define TCXO_RATE	38400000

static const struct freq_tbl ftbl_gcc_usb30_prim_master_clk_src[] = {
	F(66666667, CFG_CLK_SRC_GPLL0_EVEN, 4.5, 0, 0),
	F(133333333, CFG_CLK_SRC_GPLL0, 4.5, 0, 0),
	F(200000000, CFG_CLK_SRC_GPLL0, 3, 0, 0),
	F(240000000, CFG_CLK_SRC_GPLL0, 2.5, 0, 0),
	{ }
};

static const struct freq_tbl ftbl_gcc_pcie_0_aux_clk_src[] = {
	F(19200000, CFG_CLK_SRC_CXO, 1, 0, 0),
	{ }
};

static const struct freq_tbl ftbl_gcc_ufs_phy_axi_clk_src[] = {
	F(25000000, CFG_CLK_SRC_GPLL0_EVEN, 12, 0, 0),
	F(100000000, CFG_CLK_SRC_GPLL0_EVEN, 3, 0, 0),
	F(201500000, CFG_CLK_SRC_GPLL4, 4, 0, 0),
	F(403000000, CFG_CLK_SRC_GPLL4, 2, 0, 0),
	{ }
};

static const struct freq_tbl ftbl_gcc_ufs_phy_ice_core_clk_src[] = {
	F(100000000, CFG_CLK_SRC_GPLL0_EVEN, 3, 0, 0),
	F(201500000, CFG_CLK_SRC_GPLL4, 4, 0, 0),
	F(403000000, CFG_CLK_SRC_GPLL4, 2, 0, 0),
	{ }
};

static const struct freq_tbl ftbl_gcc_ufs_phy_phy_aux_clk_src[] = {
	F(9600000, CFG_CLK_SRC_CXO, 2, 0, 0),
	F(19200000, CFG_CLK_SRC_CXO, 1, 0, 0),
	{ }
};

static ulong sm8750_set_rate(struct clk *clk, ulong rate)
{
	struct msm_clk_priv *priv = dev_get_priv(clk->dev);
	const struct freq_tbl *freq;

	switch (clk->id) {
	case GCC_USB30_PRIM_MASTER_CLK:
		setbits_le32(priv->base + 0x52020, BIT(0));
		freq = qcom_find_freq(ftbl_gcc_usb30_prim_master_clk_src, rate);
		clk_rcg_set_rate_mnd(priv->base, 0x39030,
				     freq->pre_div, freq->m, freq->n,
				     freq->src, 8);
		return freq->freq;
	case GCC_USB30_PRIM_MOCK_UTMI_CLK:
		freq = qcom_find_freq(ftbl_gcc_pcie_0_aux_clk_src, rate);
		clk_rcg_set_rate(priv->base, 0x39048,
				 (freq->pre_div + 1) / 2, freq->src);
		return freq->freq;
	case GCC_USB3_PRIM_PHY_AUX_CLK:
		freq = qcom_find_freq(ftbl_gcc_pcie_0_aux_clk_src, rate);
		clk_rcg_set_rate(priv->base, 0x39074,
				 (freq->pre_div + 1) / 2, freq->src);
		return freq->freq;
	case GCC_UFS_PHY_AXI_CLK:
		freq = qcom_find_freq(ftbl_gcc_ufs_phy_axi_clk_src, rate);
		clk_rcg_set_rate_mnd(priv->base, 0x77034,
				     freq->pre_div, freq->m, freq->n,
				     freq->src, 8);
		return freq->freq;
	case GCC_UFS_PHY_UNIPRO_CORE_CLK:
		freq = qcom_find_freq(ftbl_gcc_ufs_phy_ice_core_clk_src, rate);
		clk_rcg_set_rate(priv->base, 0x770a4,
				 (freq->pre_div + 1) / 2, freq->src);
		return freq->freq;
	case GCC_UFS_PHY_PHY_AUX_CLK:
		freq = qcom_find_freq(ftbl_gcc_ufs_phy_phy_aux_clk_src, rate);
		clk_rcg_set_rate(priv->base, 0x770c0,
				 (freq->pre_div + 1) / 2, freq->src);
		return freq->freq;
	default:
		return 0;
	}
}

static const struct gate_clk sm8750_clks[] = {
	/* QUPv3 wrap 1 (debug UART7) */
	GATE_CLK(GCC_QUPV3_WRAP1_CORE_CLK,		0x52008, BIT(19)),
	GATE_CLK(GCC_QUPV3_WRAP1_CORE_2X_CLK,		0x52008, BIT(18)),
	GATE_CLK(GCC_QUPV3_WRAP_1_M_AHB_CLK,		0x52008, BIT(20)),
	GATE_CLK(GCC_QUPV3_WRAP_1_S_AHB_CLK,		0x52008, BIT(21)),
	GATE_CLK(GCC_QUPV3_WRAP1_S7_CLK,		0x52010, BIT(16)),
	GATE_CLK(GCC_QUPV3_WRAP1_S5_CLK,		0x52008, BIT(27)),
	GATE_CLK(GCC_QUPV3_WRAP1_S6_CLK,		0x52008, BIT(28)),

	/* UFS */
	GATE_CLK(GCC_AGGRE_UFS_PHY_AXI_CLK,		0x770f0, BIT(0)),
	GATE_CLK(GCC_UFS_PHY_AHB_CLK,			0x77028, BIT(0)),
	GATE_CLK(GCC_UFS_PHY_AXI_CLK,			0x77018, BIT(0)),
	GATE_CLK(GCC_UFS_PHY_PHY_AUX_CLK,		0x770bc, BIT(0)),
	GATE_CLK(GCC_UFS_PHY_RX_SYMBOL_0_CLK,		0x77030, BIT(0)),
	GATE_CLK(GCC_UFS_PHY_RX_SYMBOL_1_CLK,		0x770d8, BIT(0)),
	GATE_CLK(GCC_UFS_PHY_TX_SYMBOL_0_CLK,		0x7702c, BIT(0)),
	GATE_CLK(GCC_UFS_PHY_UNIPRO_CORE_CLK,		0x7706c, BIT(0)),

	/* USB3 prim + PHY */
	GATE_CLK(GCC_CFG_NOC_USB3_PRIM_AXI_CLK,		0x3908c, BIT(0)),
	GATE_CLK(GCC_USB30_PRIM_MASTER_CLK,		0x39018, BIT(0)),
	GATE_CLK(GCC_AGGRE_USB3_PRIM_AXI_CLK,		0x39090, BIT(0)),
	GATE_CLK(GCC_USB30_PRIM_SLEEP_CLK,		0x39028, BIT(0)),
	GATE_CLK(GCC_USB30_PRIM_MOCK_UTMI_CLK,		0x3902c, BIT(0)),
	GATE_CLK(GCC_USB3_PRIM_PHY_AUX_CLK,		0x39064, BIT(0)),
	GATE_CLK(GCC_USB3_PRIM_PHY_COM_AUX_CLK,		0x39068, BIT(0)),
	GATE_CLK(GCC_USB3_PRIM_PHY_PIPE_CLK,		0x3906c, BIT(0)),
};

static int sm8750_enable(struct clk *clk)
{
	struct msm_clk_priv *priv = dev_get_priv(clk->dev);

	/*
	 * The RCG parents (GPLL0 = bit 0, GPLL4 = bit 4 of the PLL vote
	 * register at 0x52020) are not guaranteed to be left on by the
	 * bootloader; vote them in before using the branches.
	 */
	switch (clk->id) {
	case GCC_USB30_PRIM_MASTER_CLK:
	case GCC_USB3_PRIM_PHY_AUX_CLK:
		setbits_le32(priv->base + 0x52020, BIT(0));
		break;
	case GCC_UFS_PHY_AXI_CLK:
	case GCC_UFS_PHY_UNIPRO_CORE_CLK:
		setbits_le32(priv->base + 0x52020, BIT(4));
		break;
	default:
		break;
	}

	switch (clk->id) {
	case GCC_AGGRE_USB3_PRIM_AXI_CLK:
		qcom_gate_clk_en(priv, GCC_USB30_PRIM_MASTER_CLK);
		fallthrough;
	case GCC_USB30_PRIM_MASTER_CLK:
		/* the master RCG needs the PHY aux clocks running */
		qcom_gate_clk_en(priv, GCC_USB3_PRIM_PHY_AUX_CLK);
		qcom_gate_clk_en(priv, GCC_USB3_PRIM_PHY_COM_AUX_CLK);
		break;
	default:
		break;
	}

	return qcom_gate_clk_en(priv, clk->id);
}

static const struct qcom_reset_map sm8750_gcc_resets[] = {
	[GCC_CAMERA_BCR] = { 0x26000 },
	[GCC_DISPLAY_BCR] = { 0x27000 },
	[GCC_EVA_BCR] = { 0x9f000 },
	[GCC_EVA_AXI0_CLK_ARES] = { 0x9f008, 2 },
	[GCC_EVA_AXI0C_CLK_ARES] = { 0x9f018, 2 },
	[GCC_GPU_BCR] = { 0x71000 },
	[GCC_PCIE_0_BCR] = { 0x6b000 },
	[GCC_PCIE_0_LINK_DOWN_BCR] = { 0x6c014 },
	[GCC_PCIE_0_NOCSR_COM_PHY_BCR] = { 0x6c020 },
	[GCC_PCIE_0_PHY_BCR] = { 0x6c01c },
	[GCC_PCIE_0_PHY_NOCSR_COM_PHY_BCR] = { 0x6c028 },
	[GCC_PCIE_PHY_BCR] = { 0x6f000 },
	[GCC_PCIE_PHY_CFG_AHB_BCR] = { 0x6f00c },
	[GCC_PCIE_PHY_COM_BCR] = { 0x6f010 },
	[GCC_PCIE_RSCC_BCR] = { 0x11000 },
	[GCC_PDM_BCR] = { 0x33000 },
	[GCC_QUPV3_WRAPPER_1_BCR] = { 0x18000 },
	[GCC_QUPV3_WRAPPER_2_BCR] = { 0x1e000 },
	[GCC_QUPV3_WRAPPER_I2C_BCR] = { 0x17000 },
	[GCC_QUSB2PHY_PRIM_BCR] = { 0x12000 },
	[GCC_QUSB2PHY_SEC_BCR] = { 0x12004 },
	[GCC_SDCC2_BCR] = { 0x14000 },
	[GCC_SDCC4_BCR] = { 0x16000 },
	[GCC_UFS_PHY_BCR] = { 0x77000 },
	[GCC_USB30_PRIM_BCR] = { 0x39000 },
	[GCC_USB3_DP_PHY_PRIM_BCR] = { 0x50008 },
	[GCC_USB3_DP_PHY_SEC_BCR] = { 0x50014 },
	[GCC_USB3_PHY_PRIM_BCR] = { 0x50000 },
	[GCC_USB3_PHY_SEC_BCR] = { 0x5000c },
	[GCC_USB3PHY_PHY_PRIM_BCR] = { 0x50004 },
	[GCC_USB3PHY_PHY_SEC_BCR] = { 0x50010 },
	[GCC_VIDEO_BCR] = { 0x32000 },
	[GCC_VIDEO_AXI0_CLK_ARES] = { 0x32018, 2 },
	[GCC_VIDEO_AXI1_CLK_ARES] = { 0x32028, 2 },
};

static const struct qcom_power_map sm8750_gdscs[] = {
	[GCC_PCIE_0_GDSC] = { 0x6b004 },
	[GCC_PCIE_0_PHY_GDSC] = { 0x6c000 },
	[GCC_UFS_MEM_PHY_GDSC] = { 0x9e000 },
	[GCC_UFS_PHY_GDSC] = { 0x77004 },
	[GCC_USB30_PRIM_GDSC] = { 0x39004 },
	[GCC_USB3_PHY_GDSC] = { 0x50018 },
};

static struct msm_clk_data sm8750_gcc_data = {
	.resets = sm8750_gcc_resets,
	.num_resets = ARRAY_SIZE(sm8750_gcc_resets),
	.clks = sm8750_clks,
	.num_clks = ARRAY_SIZE(sm8750_clks),
	.power_domains = sm8750_gdscs,
	.num_power_domains = ARRAY_SIZE(sm8750_gdscs),

	.enable = sm8750_enable,
	.set_rate = sm8750_set_rate,
};

static const struct udevice_id gcc_sm8750_of_match[] = {
	{
		.compatible = "qcom,sm8750-gcc",
		.data = (ulong)&sm8750_gcc_data,
	},
	{ }
};

U_BOOT_DRIVER(gcc_sm8750) = {
	.name		= "gcc_sm8750",
	.id		= UCLASS_NOP,
	.of_match	= gcc_sm8750_of_match,
	.bind		= qcom_cc_bind,
	.flags		= DM_FLAG_PRE_RELOC | DM_FLAG_DEFAULT_PD_CTRL_OFF,
};

/* TCSR CC */

static const struct gate_clk sm8750_tcsr_clks[] = {
	[TCSR_UFS_CLKREF_EN] = { 0x1000, BIT(0), 0, "tcsr_ufs_clkref_en" },
	[TCSR_USB2_CLKREF_EN] = { 0x2000, BIT(0), 0, "tcsr_usb2_clkref_en" },
	[TCSR_USB3_CLKREF_EN] = { 0x3000, BIT(0), 0, "tcsr_usb3_clkref_en" },
};

static struct msm_clk_data sm8750_tcsrcc_data = {
	.clks = sm8750_tcsr_clks,
	.num_clks = ARRAY_SIZE(sm8750_tcsr_clks),
};

static int tcsrcc_sm8750_clk_enable(struct clk *clk)
{
	struct msm_clk_priv *priv = dev_get_priv(clk->dev);

	printf("TCSRDBG enable id=%lu base=%llx\n", clk->id, priv->base);
	qcom_gate_clk_en(priv, clk->id);
	printf("TCSRDBG after: %08x\n", readl(priv->base + 0x2000));

	return 0;
}

static ulong tcsrcc_sm8750_clk_get_rate(struct clk *clk)
{
	return TCXO_RATE;
}

static int tcsrcc_sm8750_clk_probe(struct udevice *dev)
{
	struct msm_clk_data *data = (struct msm_clk_data *)dev_get_driver_data(dev);
	struct msm_clk_priv *priv = dev_get_priv(dev);

	priv->base = dev_read_addr(dev);
	if (priv->base == FDT_ADDR_T_NONE)
		return -EINVAL;

	priv->data = data;

	return 0;
}

static struct clk_ops tcsrcc_sm8750_clk_ops = {
	.enable = tcsrcc_sm8750_clk_enable,
	.get_rate = tcsrcc_sm8750_clk_get_rate,
};

static const struct udevice_id tcsrcc_sm8750_of_match[] = {
	{
		.compatible = "qcom,sm8750-tcsr",
		.data = (ulong)&sm8750_tcsrcc_data,
	},
	{ }
};

U_BOOT_DRIVER(tcsrcc_sm8750) = {
	.name		= "tcsrcc_sm8750",
	.id		= UCLASS_CLK,
	.of_match	= tcsrcc_sm8750_of_match,
	.ops		= &tcsrcc_sm8750_clk_ops,
	.priv_auto	= sizeof(struct msm_clk_priv),
	.probe		= tcsrcc_sm8750_clk_probe,
	.flags		= DM_FLAG_PRE_RELOC | DM_FLAG_DEFAULT_PD_CTRL_OFF,
};
