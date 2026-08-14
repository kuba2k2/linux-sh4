/*
 * setup.c
 *
 * ARRIS VIP1113 TEF support
 *
 * Copyright (c) 2011-2013 Motorola Mobility, Inc.
 * Copyright (c) 2013-2014 ARRIS Enterprises, Inc.
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * 1. Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 * 2. Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 * 3. The name of the author may not be used to endorse or promote products
 *    derived from this software without specific prior written permission.
 *
 * Alternatively, this software may be distributed under the terms of the
 * GNU General Public License ("GPL") version 2 as published by the Free
 * Software Foundation.
 *
 * THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
 * IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
 * IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
 * NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
 * DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
 * THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *
 * GPLv2 license:
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 as published
 * by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
 * FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * this program; if not, write to the Free Software Foundation, Inc., 51 Franklin Street,
 * Fifth Floor, Boston, MA 02110-1301 USA.
 *
 */

#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/delay.h>
#include <linux/io.h>
#include <linux/phy.h>
#include <linux/gpio.h>
#include <linux/i2c.h>
#include <linux/lmb.h>
#include <linux/stm/pci-glue.h>
#include <linux/stm/pio-control.h>
#include <linux/stm/platform.h>
#include <linux/stm/stxh205.h>
#include <linux/stm/sysconf.h>
#include <linux/stm/pad.h>
#include <linux/mtd/mtd.h>
#include <linux/mtd/physmap.h>
#include <linux/mtd/nand.h>
#include <linux/mtd/partitions.h>
#include <asm/irq-ilc.h>
#include <asm/setup.h>


#define PHY_RESET stm_gpio(2, 5)
#if 1	//CESAR: Probar a deshabilitar esto
#define MII_TXER stm_gpio(0, 4)
#endif
#define SBC_PWR stm_gpio(3, 7)
#if 1	//CESAR: Probar a deshabilitar esto
#define ATTINY_CS stm_gpio(11, 4)
#endif
#if 1	//CESAR: Probar a deshabilitar esto
#define TUNER_INT stm_gpio(5, 5)
#define MIPHY_SATA stm_gpio(12, 6)
#endif
#define MMC_RESET stm_gpio(14, 7)

#define MDINT ILC_IRQ(25)

#define DATA_IN(_port, _pin, _func, _retiming) \
	{ \
		.gpio = stm_gpio(_port, _pin), \
		.direction = stm_pad_gpio_direction_in, \
		.function = _func, \
		.priv = &(struct stxh205_pio_config) { \
			.retime = _retiming, \
		}, \
	}

#define CLOCK_IN(_port, _pin, _func, _retiming) \
	{ \
		.gpio = stm_gpio(_port, _pin), \
		.direction = stm_pad_gpio_direction_in, \
		.function = _func, \
		.priv = &(struct stxh205_pio_config) { \
			.retime = _retiming, \
		}, \
	}

static int use_afm_nand = 0;

static struct stm_pad_config vip1113_frontend_pins = {
	.gpios_num = 8,
	.gpios = (struct stm_pad_gpio []) {
		/* TSIN0_VALID */
		DATA_IN(5, 1, 1, RET_BYPASS(0)),
		/* TSIN0_PACKETCLK */
		DATA_IN(5, 2, 1, RET_BYPASS(0)),
		/* TSIN0_BYTECLK */
		CLOCK_IN(5, 3, 1, RET_NICLK(0)),
		/* TSIN0_DATA[7] */
		DATA_IN(5, 4, 1, RET_BYPASS(0)),
		/* TSIN1_VALID */
		DATA_IN(6, 5, 1, RET_BYPASS(0)),
		/* TSIN1_PACKETCLK */
		DATA_IN(6, 6, 1, RET_BYPASS(0)),
		/* TSIN1_BYTECLK */
		CLOCK_IN(6, 7, 1, RET_NICLK(0)),
		/* TSIN1_DATA[7] */
		DATA_IN(7, 0, 1, RET_BYPASS(0)),
	}
};

static struct stm_pad_config vip1113_spdif_pins = {
	.gpios_num = 1,
	.gpios = (struct stm_pad_gpio []) {
		STM_PAD_PIO_OUT(4, 1, 1)
	},
};

static void __init vip1113_setup(char **cmdline_p)
{
	printk(KERN_INFO "ARRIS VIP1113 TEF board initialisation\n");

	stxh205_early_device_init();

#if 1
	/*
	 * Socket CN32 DB9-1 connector (no flow control)
	 */
	stxh205_configure_asc(STXH205_ASC(10), &(struct stxh205_asc_config) {
			.hw_flow_control = 0,
			.is_console = 1, });
	/*
	 * Socket CN33 DB9-2 connector (no flow control)
	 * also CN29 as FSK UART (with flow conrtol)
	 * also JS9 SMART1 (smartcard)
	 * Note no jumpers to avoid problems with contention.
	 */
	stxh205_configure_asc(STXH205_ASC(1), &(struct stxh205_asc_config) {
			.hw_flow_control = 0, });
#else
	/* Serial port */
	stxh205_configure_asc(STXH205_ASC(1),
		&(struct stxh205_asc_config) {
			.hw_flow_control = 0,
			.is_console = 1,
		});
#endif
}

struct stm_nand_bank_data nand_flash = {
	.csn		= 0,
	.options	= NAND_USE_FLASH_BBT,
	.nr_partitions	= 1,
	.partitions	= (struct mtd_partition []) {
		{
			.name	= "nand",
			.offset	= 0,
			.size 	= MTDPART_SIZ_FULL
		},
	},
	.timing_data		= &(struct stm_nand_timing_data) {
		.sig_setup	= 50,		/* times in ns */
		.sig_hold	= 50,
		.CE_deassert	= 0,
		.WE_to_RBn	= 100,
		.wr_on		= 10,
		.wr_off		= 40,
		.rd_on		= 10,
		.rd_off		= 40,
		.chip_delay	= 30,		/* in us */
	},
//	.timing_spec = NULL,
};

static int vip1113_phy_reset(void *bus)
{
	gpio_set_value(PHY_RESET, 0);
	mdelay(10);
	gpio_set_value(PHY_RESET, 1);
	mdelay(10);

	return 0;
}

static struct stmmac_mdio_bus_data stmmac_mdio_bus = {
	.bus_id = 0,
	.phy_reset = vip1113_phy_reset,
	.phy_mask = 0,
	.probed_phy_irq = MDINT,
};

static int __init device_init(void)
{
	/* For temporary VIP1113W EPR1 support
	 * To be removed */
	int vip1113w_epr1_hack = 0;

	int bus;
	struct stm_nand_config nand_config={
		.driver = stm_nand_bch,
		.nr_banks = 1,
		.banks = &nand_flash,
#if 0
		.rbn.flex_connected = -1,};
#else
			.rbn.flex_connected = 1,
			.bch_ecc_cfg = BCH_ECC_CFG_AUTO};
#endif

#if 0
	if (use_afm_nand) {
		nand_config.driver = stm_nand_afm;
	}
#endif

	gpio_request(PHY_RESET, "PHY_RESET");
	gpio_direction_output(PHY_RESET, 0);

#if 1	//CESAR: Probar a deshabilitar esto
	/* TXER is not used in RMII mode but is still connected and
	   must configured. */
	gpio_request(MII_TXER, "MII_TXER");
	gpio_direction_output(MII_TXER, 0);
#endif

	/* LPM firmware expects this one to be setup */
	gpio_request(SBC_PWR, "SBC_PWR");
	gpio_direction_output(SBC_PWR, 0);

#if 1	//CESAR: Probar a deshabilitar esto
	gpio_request(TUNER_INT, "TUNER_INT");
	gpio_direction_input(TUNER_INT);
	gpio_export(TUNER_INT, false);
#endif

#if 1	//CESAR: Probar a deshabilitar esto
	gpio_request(MIPHY_SATA, "MIPHY_SATA");
	gpio_direction_input(MIPHY_SATA);
#endif

	stxh205_configure_ethernet(
		&(struct stxh205_ethernet_config) {
			.mode = stxh205_ethernet_mode_rmii,
			.ext_clk = 0,
			.phy_bus = 0,
			.phy_addr = -1,
			.mdio_bus_data = &stmmac_mdio_bus,
		});

	stxh205_configure_nand(&nand_config);

#ifdef CONFIG_STM_MIPHY
	if (gpio_get_value(MIPHY_SATA)) {
		stxh205_configure_miphy(&(struct stxh205_miphy_config) {
				.mode = SATA_MODE,
				.iface = UPORT_IF,
				.tx_pol_inv = 0,
				.rx_pol_inv = 0,
			});

		stxh205_configure_sata();
	}
        /* MIPHY PCIe */
	else {
		printk(KERN_INFO "VIP1113W EPR1 support !? -> Code disabled by CESAR\n");
#if 0
		/* For temporary VIP1113W EPR1 support
		 * To be removed */
		gpio_request(VIP1113W_ERP1_LED_WIFI_R, "VIP1113W_ERP1_LED_WIFI_R");
		gpio_direction_output(VIP1113W_ERP1_LED_WIFI_R, 1);
		udelay(1);
		gpio_direction_input(VIP1113W_ERP1_LED_WIFI_R);
		udelay(5);
		vip1113w_epr1_hack = !gpio_get_value(VIP1113W_ERP1_LED_WIFI_R);
		gpio_free(VIP1113W_ERP1_LED_WIFI_R);

                /* Configuration for PCIe WiFi module */
                gpio_request(PCIE_RF_EN, "PCIE_RF_EN");
                gpio_direction_output(PCIE_RF_EN, 1);
                gpio_free(PCIE_RF_EN);

                gpio_request(PCIE_WAKE, "PCIE_WAKE");
                gpio_direction_input(PCIE_WAKE);
                gpio_free(PCIE_WAKE);

                gpio_request(PCIE_CLRREQ, "PCIE_CLRREQ");
                gpio_direction_input(PCIE_CLRREQ);
                gpio_free(PCIE_CLRREQ);

		/* For temporary VIP1113W EPR1 support
		 * To be removed */
		if (vip1113w_epr1_hack) {
			printk(KERN_INFO "Using temporary VIP1113W EPR1 hack\n");
	                gpio_request(PCIE_POR, "PCIE_POR_VIP1113W_EPR1");
	                gpio_direction_output(PCIE_POR, 1); // Active low
	                gpio_free(PCIE_POR);

	                gpio_request(PCIE_RST, "PCIE_RST_VIP1113W_EPR1");
	                gpio_direction_output(PCIE_RST, 1); // Active low
	                gpio_free(PCIE_RST);

	                stxh205_configure_miphy(&(struct stxh205_miphy_config) {
					.mode = PCIE_MODE,
					.iface = UPORT_IF,
				});

			stxh205_configure_pcie(&(struct stxh205_pcie_config) {
					.reset_gpio = PCIE_RST_VIP1113W_EPR1,
				});
		}
		else {
	                gpio_request(PCIE_POR, "PCIE_POR");
	                gpio_direction_output(PCIE_POR, 1); // Active low
	                gpio_free(PCIE_POR);

	                gpio_request(PCIE_RST, "PCIE_RST");
	                gpio_direction_output(PCIE_RST, 1); // Active low
	                gpio_free(PCIE_RST);

	                stxh205_configure_miphy(&(struct stxh205_miphy_config) {
					.mode = PCIE_MODE,
					.iface = UPORT_IF,
				});

			stxh205_configure_pcie(&(struct stxh205_pcie_config) {
					.reset_gpio = PCIE_RST,
				});
		}
                /* End PCIe */
#endif
	}
#endif

	stxh205_configure_usb(0);

	if (!vip1113w_epr1_hack) {
		printk(KERN_INFO "CESAR >>>>> stxh205_configure_usb(1)\n");
		stxh205_configure_usb(1);
	}

#if 1	//CESAR: Probar a deshabilitar esto
	/* Front panel ATtiny SPI bus */
	stxh205_configure_ssc_spi(STXH205_SSC(1),
		&(struct stxh205_ssc_config) {
			.routing.ssc1.sclk = stxh205_ssc1_sclk_pio4_6,
			.routing.ssc1.mtsr = stxh205_ssc1_mtsr_pio4_7,
			.routing.ssc1.mrst = stxh205_ssc1_mrst_pio11_7,
		});
#endif

#if 1	//CESAR: Probar a deshabilitar esto
	spi_register_board_info(
		&(struct spi_board_info) {
			.modalias = "vip1113_attiny48",
			.chip_select = ATTINY_CS,
			.max_speed_hz = 1000000,
		}, 1);
#endif

#if 1	//CESAR: Probar a deshabilitar esto
	/* Tuner I2C */
	stxh205_configure_ssc_i2c(STXH205_SSC(0),
		&(struct stxh205_ssc_config) {
			.routing.ssc0.sclk = stxh205_ssc0_sclk_pio6_2,
			.routing.ssc0.mtsr = stxh205_ssc0_mtsr_pio6_3,
		});
#endif

#if 1	//CESAR: Probar a deshabilitar esto
	/* Internal I2C (OLED, RF4CE etc) */
	bus = stxh205_configure_ssc_i2c(STXH205_SSC(12), NULL);
	i2c_register_board_info(bus,
		&(struct i2c_board_info) {
			I2C_BOARD_INFO("gp50x", 0x0a),
		}, 1);
#endif

	/* HDMI I2C */
	stxh205_configure_ssc_i2c(STXH205_SSC(11), NULL);

        /* Frontend */
	stm_pad_claim(&vip1113_frontend_pins, "vip1113");

	/* Setup IR, we are not using LIRC but the same
	 * setup is needed for KreaTV driver */
	stxh205_configure_lirc(&(struct stxh205_lirc_config) {
			.rx_mode = stxh205_lirc_rx_mode_ir, });

	stm_pad_claim(&vip1113_spdif_pins, "vip1113");

	set_irq_type(MDINT, IRQ_TYPE_LEVEL_LOW);

        /* MMC */
        gpio_request(MMC_RESET, NULL);
        gpio_direction_output(MMC_RESET, 1); /* active low */
        gpio_free(MMC_RESET);

	stxh205_configure_mmc(&(struct stxh205_mmc_config) {
			.emmc = 0,
//			.broken_wp = 1,
		});

#if 1	//CESAR: Probar a deshabilitar esto
        gpio_free(MIPHY_SATA);
#endif

	return 0;
}
arch_initcall(device_init);

#ifdef CONFIG_PCI
int pcibios_map_platform_irq(struct pci_dev *dev, u8 slot, u8 pin)
{
	return stm_pci_legacy_irq(dev);
}
#endif

struct sh_machine_vector mv_vip1113 __initmv = {
	.mv_name = "vip1113",
	.mv_setup = vip1113_setup,
	.mv_nr_irqs = NR_IRQS,
};

#if defined(CONFIG_HIBERNATION_ON_MEMORY)

#include "../../kernel/cpu/sh4/stm_hom.h"

int vip1113_freeze(void)
{
	gpio_set_value(PHY_RESET, 0);
	return 0;
}

int vip1113_defrost(void)
{
	vip1113_phy_reset(NULL);
	return 0;
}

static struct stm_hom_board vip1113_hom = {
	.freeze = vip1113_freeze,
	.restore = vip1113_defrost,
};

static int __init vip1113_hom_register(void)
{
	return stm_hom_board_register(&vip1113_hom);
}

module_init(vip1113_hom_register);
#endif
