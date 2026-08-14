/*
 * Minimal Platform driver for the Realtek RTL8363SB ethernet switch
 *
 * Copyright (C) 2013 STMicroelectronics
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * Author: Giuseppe Cavallaro <peppe.cavallaro@st.com>
 *
 * This driver is based on the rtl8367 development comes from
 * 	https://dev.openwrt.org
 *
 * This is a minimal driver and several features have been not implemented:
 * VLAN, LED mngm, switch mngm, MIBS ...
 *
 * This switch has been tested on ST platform (b2066 - STx7108M) using the
 * stmmac Ethernet driver configured to work with a fixed PHY. This is to
 * guarantee that the iface can be fully configured by the user although
 * with limitations.
 *
 * This driver is so far from the final solution due to all the missing features
 * and the needed to be managed by the stmmac.
 *
 */
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/delay.h>
#include <linux/skbuff.h>
#include <linux/rtl8367.h>	/* share the same Header with 8367 chips */

#include "rtl8366_smi.h"

#define RTL8363_RESET_DELAY	1000	/* msecs */

#define RTL8363_PHY_ADDR_MAX	8
#define RTL8363_PHY_REG_MAX	31

#define RTL8363_CHIP_NUMBER_REG			0x1300

#define RTL8363_CHIP_VER_REG			0x1301
#define   RTL8363_CHIP_VER_RLVID_SHIFT		12
#define   RTL8363_CHIP_VER_RLVID_MASK		0xf

#define RTL8363_CHIP_MODE_REG			0x1302
#define   RTL8363_CHIP_MODE_MASK		0x7

#define RTL8363_CHIP_DEBUG0_REG			0x1303
#define   RTL8363_CHIP_DEBUG0_DUMMY0(_x)	BIT(8 + (_x))

#define RTL8363_CHIP_DEBUG1_REG			0x1304

#define RTL8363_DIS_REG				0x1305
#define   RTL8363_DIS_SKIP_MII_RXER(_x)		BIT(12 + (_x))
#define   RTL8363_DIS_RGMII_SHIFT(_x)		(4 * (_x))
#define   RTL8363_DIS_RGMII_MASK		0x7

#define RTL8363_EXT_RGMXF_REG(_x)		(0x1306 + (_x))
#define   RTL8363_EXT_RGMXF_DUMMY0_SHIFT	5
#define   RTL8363_EXT_RGMXF_DUMMY0_MASK	0x7ff
#define   RTL8363_EXT_RGMXF_TXDELAY_SHIFT	3
#define   RTL8363_EXT_RGMXF_TXDELAY_MASK	1
#define   RTL8363_EXT_RGMXF_RXDELAY_MASK	0x7

#define RTL8363_DI_FORCE_REG(_x)		(0x1310 + (_x))
#define   RTL8363_DI_FORCE_MODE			BIT(12)
#define   RTL8363_DI_FORCE_NWAY			BIT(7)
#define   RTL8363_DI_FORCE_TXPAUSE		BIT(6)
#define   RTL8363_DI_FORCE_RXPAUSE		BIT(5)
#define   RTL8363_DI_FORCE_LINK			BIT(4)
#define   RTL8363_DI_FORCE_DUPLEX		BIT(2)
#define   RTL8363_DI_FORCE_SPEED_MASK		3
#define   RTL8363_DI_FORCE_SPEED_10		0
#define   RTL8363_DI_FORCE_SPEED_100		1
#define   RTL8363_DI_FORCE_SPEED_1000		2

#define RTL8363_MAC_FORCE_REG(_x)		(0x1312 + (_x))

#define RTL8363_CHIP_RESET_REG			0x1322
#define   RTL8363_CHIP_RESET_SW			BIT(1)
#define   RTL8363_CHIP_RESET_HW			BIT(0)

#define RTL8363_RTL_MAGIC_ID_REG		0x13c2
#define   RTL8363_RTL_MAGIC_ID_VAL		0x0249

#define RTL8363_IA_CTRL_REG			0x1f00
#define   RTL8363_IA_CTRL_RW(_x)		((_x) << 1)
#define   RTL8363_IA_CTRL_RW_READ		RTL8363_IA_CTRL_RW(0)
#define   RTL8363_IA_CTRL_RW_WRITE		RTL8363_IA_CTRL_RW(1)
#define   RTL8363_IA_CTRL_CMD_MASK		BIT(0)

#define RTL8363_IA_STATUS_REG			0x1f01
#define   RTL8363_IA_STATUS_PHY_BUSY		BIT(2)
#define   RTL8363_IA_STATUS_SDS_BUSY		BIT(1)
#define   RTL8363_IA_STATUS_MDX_BUSY		BIT(0)

#define RTL8363_IA_ADDRESS_REG			0x1f02

#define RTL8363_IA_WRITE_DATA_REG		0x1f03
#define RTL8363_IA_READ_DATA_REG		0x1f04

#define RTL8363_INTERNAL_PHY_REG(_a, _r)	(0x2000 + 32 * (_a) + (_r))

#define RTL8363_CPU_PORT_NUM		9
#define RTL8363_NUM_PORTS		10

struct rtl8363_initval {
	u16 reg;
	u16 val;
};

#define REG_RD(_smi, _reg, _val)					\
	do {								\
		err = rtl8366_smi_read_reg(_smi, _reg, _val);		\
		if (err)						\
			return err;					\
	} while (0)

#define REG_WR(_smi, _reg, _val)					\
	do {								\
		err = rtl8366_smi_write_reg(_smi, _reg, _val);		\
		if (err)						\
			return err;					\
	} while (0)

#define REG_RMW(_smi, _reg, _mask, _val)				\
	do {								\
		err = rtl8366_smi_rmwr(_smi, _reg, _mask, _val);	\
		if (err)						\
			return err;					\
	} while (0)

static const struct rtl8363_initval rtl8363_initval_table[] = {
	{0x1303, 0x0778}, {0x1304, 0x7777}, {0x13E2, 0x01FE}, {0x1310, 0x1075},
	{0x1305, 0x0003}, {0x1B03, 0x0876}, {0x1200, 0x7FC4}, {0x1305, 0xC000},
	{0x121E, 0x03CA}, {0x1233, 0x0352}, {0x1234, 0x0064}, {0x1237, 0x0096},
	{0x1238, 0x0078}, {0x1239, 0x0084}, {0x123A, 0x0030}, {0x205F, 0x0002},
	{0x2059, 0x1A00}, {0x205F, 0x0000}, {0x207F, 0x0002}, {0x2077, 0x0000},
	{0x2078, 0x0000}, {0x2079, 0x0000}, {0x207A, 0x0000}, {0x207B, 0x0000},
	{0x207F, 0x0000}, {0x205F, 0x0002}, {0x2053, 0x0000}, {0x2054, 0x0000},
	{0x2055, 0x0000}, {0x2056, 0x0000}, {0x2057, 0x0000}, {0x205F, 0x0000},
	{0x133F, 0x0030}, {0x133E, 0x000E}, {0x221F, 0x0005}, {0x2205, 0x8B86},
	{0x2206, 0x800E}, {0x221F, 0x0000}, {0x133F, 0x0010}, {0x12A3, 0x2200},
	{0x6107, 0xE58B}, {0x6103, 0xA970}, {0x0018, 0x0F00}, {0x0038, 0x0F00},
	{0x0058, 0x0F00}, {0x0078, 0x0F00}, {0x0098, 0x0F00}, {0x133F, 0x0030},
	{0x133E, 0x000E}, {0x221F, 0x0005}, {0x2205, 0x8B6E}, {0x2206, 0x0000},
	{0x220F, 0x0100}, {0x2205, 0xFFF6}, {0x2206, 0x0080}, {0x2205, 0x8000},
	{0x2206, 0x0280}, {0x2206, 0x2BF7}, {0x2206, 0x00E0}, {0x2206, 0xFFF7},
	{0x2206, 0xA080}, {0x2206, 0x02AE}, {0x2206, 0xF602}, {0x2206, 0x0153},
	{0x2206, 0x0201}, {0x2206, 0x6602}, {0x2206, 0x8044}, {0x2206, 0x0201},
	{0x2206, 0x7CE0}, {0x2206, 0x8B8C}, {0x2206, 0xE18B}, {0x2206, 0x8D1E},
	{0x2206, 0x01E1}, {0x2206, 0x8B8E}, {0x2206, 0x1E01}, {0x2206, 0xA000},
	{0x2206, 0xE4AE}, {0x2206, 0xD8EE}, {0x2206, 0x85C0}, {0x2206, 0x00EE},
	{0x2206, 0x85C1}, {0x2206, 0x00EE}, {0x2206, 0x8AFC}, {0x2206, 0x07EE},
	{0x2206, 0x8AFD}, {0x2206, 0x73EE}, {0x2206, 0xFFF6}, {0x2206, 0x00EE},
	{0x2206, 0xFFF7}, {0x2206, 0xFC04}, {0x2206, 0xF8E0}, {0x2206, 0x8B8E},
	{0x2206, 0xAD20}, {0x2206, 0x0302}, {0x2206, 0x8050}, {0x2206, 0xFC04},
	{0x2206, 0xF8F9}, {0x2206, 0xE08B}, {0x2206, 0x85AD}, {0x2206, 0x2548},
	{0x2206, 0xE08A}, {0x2206, 0xE4E1}, {0x2206, 0x8AE5}, {0x2206, 0x7C00},
	{0x2206, 0x009E}, {0x2206, 0x35EE}, {0x2206, 0x8AE4}, {0x2206, 0x00EE},
	{0x2206, 0x8AE5}, {0x2206, 0x00E0}, {0x2206, 0x8AFC}, {0x2206, 0xE18A},
	{0x2206, 0xFDE2}, {0x2206, 0x85C0}, {0x2206, 0xE385}, {0x2206, 0xC102},
	{0x2206, 0x2DAC}, {0x2206, 0xAD20}, {0x2206, 0x12EE}, {0x2206, 0x8AE4},
	{0x2206, 0x03EE}, {0x2206, 0x8AE5}, {0x2206, 0xB7EE}, {0x2206, 0x85C0},
	{0x2206, 0x00EE}, {0x2206, 0x85C1}, {0x2206, 0x00AE}, {0x2206, 0x1115},
	{0x2206, 0xE685}, {0x2206, 0xC0E7}, {0x2206, 0x85C1}, {0x2206, 0xAE08},
	{0x2206, 0xEE85}, {0x2206, 0xC000}, {0x2206, 0xEE85}, {0x2206, 0xC100},
	{0x2206, 0xFDFC}, {0x2206, 0x0400}, {0x2205, 0xE142}, {0x2206, 0x0701},
	{0x2205, 0xE140}, {0x2206, 0x0405}, {0x220F, 0x0000}, {0x221F, 0x0000},
	{0x133E, 0x000E}, {0x133F, 0x0010}, {0x13EB, 0x11BB}, {0x207F, 0x0002},
	{0x2073, 0x1D22}, {0x207F, 0x0000}, {0x133F, 0x0030}, {0x133E, 0x000E},
	{0x2200, 0x1340}, {0x133E, 0x000E}, {0x133F, 0x0010}, {0x2000, 0x1940},
	{0x2060, 0x1940}, {0x2080, 0x1940}, {0x2017, 0xA100}, {0x2077, 0xA100},
	{0x2097, 0xA100},
};

static int rtl8363_write_initvals(struct rtl8366_smi *smi,
				  const struct rtl8363_initval *initvals,
				  int count)
{
	int err;
	int i;

	for (i = 0; i < count; i++)
		REG_WR(smi, initvals[i].reg, initvals[i].val);

	return 0;
}

static int rtl8363_read_phy_reg(struct rtl8366_smi *smi,
				u32 phy_addr, u32 phy_reg, u32 * val)
{
	int timeout;
	u32 data;
	int err;

	if (phy_addr > RTL8363_PHY_ADDR_MAX)
		return -EINVAL;

	if (phy_reg > RTL8363_PHY_REG_MAX)
		return -EINVAL;

	REG_RD(smi, RTL8363_IA_STATUS_REG, &data);
	if (data & RTL8363_IA_STATUS_PHY_BUSY)
		return -ETIMEDOUT;

	/* prepare address */
	REG_WR(smi, RTL8363_IA_ADDRESS_REG,
	       RTL8363_INTERNAL_PHY_REG(phy_addr, phy_reg));

	/* send read command */
	REG_WR(smi, RTL8363_IA_CTRL_REG,
	       RTL8363_IA_CTRL_CMD_MASK | RTL8363_IA_CTRL_RW_READ);

	timeout = 5;
	do {
		REG_RD(smi, RTL8363_IA_STATUS_REG, &data);
		if ((data & RTL8363_IA_STATUS_PHY_BUSY) == 0)
			break;

		if (timeout--) {
			pr_err("%s: phy read timed out\n", __func__);
			return -ETIMEDOUT;
		}

		udelay(1);
	} while (1);

	/* read data */
	REG_RD(smi, RTL8363_IA_READ_DATA_REG, val);

	return 0;
}

static int rtl8363_write_phy_reg(struct rtl8366_smi *smi,
				 u32 phy_addr, u32 phy_reg, u32 val)
{
	int timeout;
	u32 data;
	int err;

	if (phy_addr > RTL8363_PHY_ADDR_MAX)
		return -EINVAL;

	if (phy_reg > RTL8363_PHY_REG_MAX)
		return -EINVAL;

	REG_RD(smi, RTL8363_IA_STATUS_REG, &data);
	if (data & RTL8363_IA_STATUS_PHY_BUSY)
		return -ETIMEDOUT;

	/* preapre data */
	REG_WR(smi, RTL8363_IA_WRITE_DATA_REG, val);

	/* prepare address */
	REG_WR(smi, RTL8363_IA_ADDRESS_REG,
	       RTL8363_INTERNAL_PHY_REG(phy_addr, phy_reg));

	/* send write command */
	REG_WR(smi, RTL8363_IA_CTRL_REG,
	       RTL8363_IA_CTRL_CMD_MASK | RTL8363_IA_CTRL_RW_WRITE);

	timeout = 5;
	do {
		REG_RD(smi, RTL8363_IA_STATUS_REG, &data);
		if ((data & RTL8363_IA_STATUS_PHY_BUSY) == 0)
			break;

		if (timeout--) {
			pr_err("%s: phy write timed out\n", __func__);
			return -ETIMEDOUT;
		}

		udelay(1);
	} while (1);

	return 0;
}

static int rtl8363_init_all_regs(struct rtl8366_smi *smi, unsigned mode)
{
	const struct rtl8363_initval *initvals;
	int count;
	int err;

	initvals = rtl8363_initval_table;
	count = ARRAY_SIZE(rtl8363_initval_table);

	err = rtl8363_write_initvals(smi, initvals, count);
	return err;
}

static int rtl8363_init_regs(struct rtl8366_smi *smi)
{
	u32 data;
	u32 rlvid;
	u32 mode;
	int err;

	REG_WR(smi, RTL8363_RTL_MAGIC_ID_REG, RTL8363_RTL_MAGIC_ID_VAL);

	REG_RD(smi, RTL8363_CHIP_VER_REG, &data);
	rlvid = (data >> RTL8363_CHIP_VER_RLVID_SHIFT) &
	    RTL8363_CHIP_VER_RLVID_MASK;

	REG_RD(smi, RTL8363_CHIP_MODE_REG, &data);
	mode = data & RTL8363_CHIP_MODE_MASK;

	pr_debug("rtl8363_init_regs: data 0x%x, mode 0x%x\n", data, mode);

	err = rtl8363_init_all_regs(smi, mode);

	return err;
}

static int rtl8363_reset_chip(struct rtl8366_smi *smi)
{
	int timeout = 10;
	int err;
	u32 data;

	REG_WR(smi, RTL8363_CHIP_RESET_REG, RTL8363_CHIP_RESET_HW);
	msleep(RTL8363_RESET_DELAY);

	do {
		REG_RD(smi, RTL8363_CHIP_RESET_REG, &data);
		if (!(data & RTL8363_CHIP_RESET_HW))
			break;

		msleep(1);
	} while (--timeout);

	if (!timeout) {
		dev_err(smi->parent, "chip reset timed out\n");
		return -ETIMEDOUT;
	}

	return 0;
}

static int rtl8363_extif_set_mode(struct rtl8366_smi *smi, int id,
				  enum rtl8367_extif_mode mode)
{
	int err;

	/* set port mode */
	switch (mode) {
	case RTL8367_EXTIF_MODE_RGMII:
	case RTL8367_EXTIF_MODE_RGMII_33V:
		REG_WR(smi, RTL8363_CHIP_DEBUG0_REG, 0x0367);
		REG_WR(smi, RTL8363_CHIP_DEBUG1_REG, 0x7777);
		break;

	case RTL8367_EXTIF_MODE_GMII:
		REG_RMW(smi, RTL8363_CHIP_DEBUG0_REG,
			RTL8363_CHIP_DEBUG0_DUMMY0(id),
			RTL8363_CHIP_DEBUG0_DUMMY0(id));
		REG_RMW(smi, RTL8363_EXT_RGMXF_REG(id), BIT(6), BIT(6));
		break;

	default:
		dev_err(smi->parent,
			"invalid mode for external interface %d\n", id);
		return -EINVAL;
	}

	REG_RMW(smi, RTL8363_DIS_REG,
		RTL8363_DIS_RGMII_MASK << RTL8363_DIS_RGMII_SHIFT(id),
		mode << RTL8363_DIS_RGMII_SHIFT(id));

	return 0;
}

static int rtl8363_extif_set_force(struct rtl8366_smi *smi, int id,
				   struct rtl8367_port_ability *pa)
{
	u32 mask;
	u32 val;
	int err;

	mask = (RTL8363_DI_FORCE_MODE |
		RTL8363_DI_FORCE_NWAY |
		RTL8363_DI_FORCE_TXPAUSE |
		RTL8363_DI_FORCE_RXPAUSE |
		RTL8363_DI_FORCE_LINK |
		RTL8363_DI_FORCE_DUPLEX | RTL8363_DI_FORCE_SPEED_MASK);

	val = pa->speed;
	val |= pa->force_mode ? RTL8363_DI_FORCE_MODE : 0;
	val |= pa->nway ? RTL8363_DI_FORCE_NWAY : 0;
	val |= pa->txpause ? RTL8363_DI_FORCE_TXPAUSE : 0;
	val |= pa->rxpause ? RTL8363_DI_FORCE_RXPAUSE : 0;
	val |= pa->link ? RTL8363_DI_FORCE_LINK : 0;
	val |= pa->duplex ? RTL8363_DI_FORCE_DUPLEX : 0;

	REG_RMW(smi, RTL8363_DI_FORCE_REG(id), mask, val);

	return 0;
}

static int rtl8363_extif_set_rgmii_delay(struct rtl8366_smi *smi, int id,
					 unsigned txdelay, unsigned rxdelay)
{
	u32 mask;
	u32 val;
	int err;

	mask = (RTL8363_EXT_RGMXF_RXDELAY_MASK |
		(RTL8363_EXT_RGMXF_TXDELAY_MASK <<
		 RTL8363_EXT_RGMXF_TXDELAY_SHIFT));

	val = rxdelay;
	val |= txdelay << RTL8363_EXT_RGMXF_TXDELAY_SHIFT;

	REG_RMW(smi, RTL8363_EXT_RGMXF_REG(id), mask, val);

	return 0;
}

static int rtl8363_extif_init(struct rtl8366_smi *smi, int id,
			      struct rtl8367_extif_config *cfg)
{
	enum rtl8367_extif_mode mode;
	int err;

	mode = (cfg) ? cfg->mode : RTL8367_EXTIF_MODE_DISABLED;

	err = rtl8363_extif_set_mode(smi, id, mode);
	if (err)
		return err;

	if (mode != RTL8367_EXTIF_MODE_DISABLED) {

		pr_debug("rtl8363_extif_init: force link ability for port %d\n",
			 id);

		err = rtl8363_extif_set_force(smi, id, &cfg->ability);
		if (err)
			return err;

		err = rtl8363_extif_set_rgmii_delay(smi, id, cfg->txdelay,
						    cfg->rxdelay);
		if (err)
			return err;
	}

	return 0;
}

static int rtl8363_setup(struct rtl8366_smi *smi)
{
	struct rtl8367_platform_data *pdata;
	int err;

	pdata = smi->parent->platform_data;

	err = rtl8363_init_regs(smi);
	if (err)
		return err;

	/* initialize the interfaces and force the link property if passed
	 * from the platform.
	 */
	err = rtl8363_extif_init(smi, 0, pdata->extif0_cfg);
	if (err)
		return err;

	err = rtl8363_extif_init(smi, 1, pdata->extif1_cfg);
	if (err)
		return err;

	/*
	 * TODO: VLAN and LED group management not supported
	 */

	return 0;
}

static int rtl8363_mii_read(struct mii_bus *bus, int addr, int reg)
{
	struct rtl8366_smi *smi = bus->priv;
	u32 val = 0;
	int err;

	err = rtl8363_read_phy_reg(smi, addr, reg, &val);
	if (err)
		return 0xffff;

	return val;
}

static int rtl8363_mii_write(struct mii_bus *bus, int addr, int reg, u16 val)
{
	struct rtl8366_smi *smi = bus->priv;
	u32 t;
	int err;

	err = rtl8363_write_phy_reg(smi, addr, reg, val);
	if (err)
		return err;

	/* flush write */
	(void)rtl8363_read_phy_reg(smi, addr, reg, &t);

	return err;
}

static int rtl8363_en_ports(struct rtl8366_smi *smi, int port, int enable)
{
	/* Enabled all by default conf. */
	return 0;
}

static struct rtl8366_smi_ops rtl8363_smi_ops = {
	.reset_chip = rtl8363_reset_chip,
	.setup = rtl8363_setup,

	.mii_read = rtl8363_mii_read,
	.mii_write = rtl8363_mii_write,
	.enable_port = rtl8363_en_ports,
};

static int __devinit rtl8363_probe(struct platform_device *pdev)
{
	struct rtl8367_platform_data *pdata;
	struct rtl8366_smi *smi;
	int err;

	pdata = pdev->dev.platform_data;
	if (!pdata) {
		dev_err(&pdev->dev, "no platform data specified\n");
		err = -EINVAL;
		goto err_out;
	}

	smi = rtl8366_smi_alloc(&pdev->dev);
	if (!smi) {
		err = -ENOMEM;
		goto err_out;
	}

	smi->gpio_sda = pdata->gpio_sda;
	smi->gpio_sck = pdata->gpio_sck;
	smi->hw_reset = pdata->hw_reset;

	smi->clk_delay = 1500;
	smi->cmd_read = 0xb9;
	smi->cmd_write = 0xb8;
	smi->ops = &rtl8363_smi_ops;
	smi->cpu_port = RTL8363_CPU_PORT_NUM;
	smi->num_ports = RTL8363_NUM_PORTS;

	err = rtl8366_smi_init(smi);
	if (err)
		goto err_free_smi;

	platform_set_drvdata(pdev, smi);

	/* TODO: Do not implement switch API */

	pr_info("rtl8363_probe: SMI initialisation done...\n");

	return 0;

	platform_set_drvdata(pdev, NULL);
	rtl8366_smi_cleanup(smi);
err_free_smi:
	kfree(smi);
err_out:
	return err;
}

static int __devexit rtl8363_remove(struct platform_device *pdev)
{
	struct rtl8366_smi *smi = platform_get_drvdata(pdev);

	if (smi) {
		platform_set_drvdata(pdev, NULL);
		rtl8366_smi_cleanup(smi);
		kfree(smi);
	}

	return 0;
}

static void rtl8363_shutdown(struct platform_device *pdev)
{
	struct rtl8366_smi *smi = platform_get_drvdata(pdev);

	if (smi)
		rtl8363_reset_chip(smi);
}

static struct platform_driver rtl8363_driver = {
	.driver = {
		   .name = "RTL8363SB",
		   .owner = THIS_MODULE,
		   },
	.probe = rtl8363_probe,
	.remove = __devexit_p(rtl8363_remove),
	.shutdown = rtl8363_shutdown,
};

static int __init rtl8363_module_init(void)
{
	return platform_driver_register(&rtl8363_driver);
}

module_init(rtl8363_module_init);

static void __exit rtl8363_module_exit(void)
{
	platform_driver_unregister(&rtl8363_driver);
}

module_exit(rtl8363_module_exit);

MODULE_AUTHOR("Giuseppe Cavallaro <peppe.cavallaro@st.com>");
MODULE_LICENSE("GPL v2");
MODULE_ALIAS("platform:" "RTL8363SB");
