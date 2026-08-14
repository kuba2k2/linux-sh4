/*
 * setup.c
 *
 * KreaTV VIP19x3 board support.
 *
 * Copyright (C) 2008 STMicroelectronics Limited
 * Author: Stuart Menefy (stuart.menefy@st.com)
 *
 * Copyright (c) 2008, 2010 Motorola, Inc.
 * Copyright (c) 2011-2012 Motorola Mobility, Inc.
 * Copyright (c) 2012-2013 Motorola Mobility, Inc.
 * Copyright (c) 2013 ARRIS Enterprises, Inc.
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
#include <linux/leds.h>
#include <linux/stm/platform.h>
#include <linux/stm/stx7105.h>
#include <linux/stm/pio.h>
#include <linux/stm/emi.h>
#include <linux/mtd/mtd.h>
#include <linux/mtd/nand.h>
#include <linux/stm/nand.h>
#include <linux/stm/sysconf.h>
#include <linux/mtd/physmap.h>
#include <linux/mtd/partitions.h>
#include <linux/phy.h>
#include <linux/gpio_keys.h>
#include <linux/input.h>
#include <linux/bpa2.h>
#include <linux/bootmem.h>
#include <asm/irq-ilc.h>
#include <asm/irl.h>
#include <asm/io.h>
#include <asm/setup.h>

#define VIP19X3_PHY_MODE stm_gpio(14, 3)
#define VIP19X3_PHY_RESET stm_gpio(14, 4)
#define VIP18XX_ATTINY_CS stm_gpio(2, 4)
#define TUNER_INT stm_gpio(13, 3)

#define MDINT ILC_EXT_IRQ(6)

extern void bpa_init(void);

static struct stm_pad_config vip19x3_frontend_pins = {
	.gpios_num = 8,
	.gpios = (struct stm_pad_gpio []) {
		/* TSIN0_VALID */
		STM_PAD_PIO_IN(13, 6, -1),
		/* TSIN0_PACKETCLK */
		STM_PAD_PIO_IN(14, 0, -1),
		/* TSIN0_BYTECLK */
		STM_PAD_PIO_IN(13, 5, -1),
		/* TSIN0_DATA[7] */
		STM_PAD_PIO_IN(13, 4, -1),
		/* TSIN1_VALID */
		STM_PAD_PIO_IN(12, 2, -1),
		/* TSIN1_PACKETCLK */
		STM_PAD_PIO_IN(12, 4, -1),
		/* TSIN1_BYTECLK */
		STM_PAD_PIO_IN(12, 1, -1),
		/* TSIN1_DATA[7] */
		STM_PAD_PIO_IN(12, 0, -1),
	}
};

static void __init vip19x3_setup(char** cmdline_p)
{
	char command_line[COMMAND_LINE_SIZE + 1];
	int is_disabled = 0;

	printk(KERN_DEBUG "KreaTV VIP19x3 board initialisation\n");

	memcpy(command_line, *cmdline_p, COMMAND_LINE_SIZE);
	command_line[COMMAND_LINE_SIZE] = '\0';
	if (strstr(command_line, "rbl_mode=2") != NULL) {
		/* Advanced security mode, disable uart */
		is_disabled = 1;
	}

	bpa_init();

	stx7105_early_device_init();

	stx7105_configure_asc(1,
		&(struct stx7105_asc_config) {
			.hw_flow_control = 0,
			.is_console = 1,
		        .is_disabled = is_disabled,
		});

	/* Front panel UART */
	stx7105_configure_asc(2,
		&(struct stx7105_asc_config) {
			.routing.asc2 = stx7105_asc2_pio4,
			.hw_flow_control = 0,
			.is_console = 0,
		});
}

static struct mtd_partition nand_partitions[] = {
	{
		.name	= "NAND home",
		.offset	= 0,
		.size	= MTDPART_SIZ_FULL
	},
};

static struct stm_nand_bank_data nand_bank_data = {
	.nr_partitions	= ARRAY_SIZE(nand_partitions),
	.partitions	= nand_partitions,
	.options	= NAND_USE_FLASH_BBT,

	.emi_withinbankoffset	= 0,

	.timing_data = &(struct stm_nand_timing_data) {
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
};

static int vip19x3_phy_reset(void *bus)
{
	gpio_set_value(VIP19X3_PHY_RESET, 1);
	udelay(100);
	gpio_set_value(VIP19X3_PHY_RESET, 0);

	return 0;
}

static struct stmmac_mdio_bus_data stmmac_mdio_bus = {
	.bus_id = 0,
	.phy_reset = vip19x3_phy_reset,
	.phy_mask = 0,
	.probed_phy_irq = MDINT,
};

static int __init device_init(void)
{
	struct sysconf_field *sc;
	int bootmode;
	unsigned int mii_mode;

	sc = sysconf_claim(SYS_STA, 1, 15, 16, "bootmode");
	bootmode = sysconf_read(sc);
	sysconf_release(sc);

	/* From ST target pack 29:
	   Interconnect registers with reset values not equal to
	   the default ones --N_VSTNOC
	   Move from DISP->COMPO->DMU->TS to TS->COMPO->DISP->DMU
	*/
	writel(0x0b080a09, 0xfe243000);

	stx7105_configure_sata(0);

	stx7105_configure_pwm(&(struct stx7105_pwm_config) {
				.out0 = stx7105_pwm_out0_pio4_4, });

	gpio_request(TUNER_INT, "TUNER_INT");
	gpio_direction_input(TUNER_INT);
	gpio_export(TUNER_INT, false);

        /* Frontend */
	stm_pad_claim(&vip19x3_frontend_pins, "vip19x3");

	/* General I2C (SCART switch, tuners etc) */
	stx7105_configure_ssc_i2c(0, NULL);
	if (bootmode > 0) {
		/* VIP18xx OLED I2C */
		stx7105_configure_ssc_i2c(2, &(struct stx7105_ssc_config) {
			.routing.ssc2.sclk = stx7105_ssc2_sclk_pio3_4,
			.routing.ssc2.mtsr = stx7105_ssc2_mtsr_pio3_5,
			.routing.ssc2.mrst = stx7105_ssc2_mrst_pio3_5 });
	}
	/* HDMI I2C */
	stx7105_configure_ssc_i2c(3, &(struct stx7105_ssc_config) {
                        .routing.ssc3.sclk = stx7105_ssc3_sclk_pio3_6,
			.routing.ssc3.mtsr = stx7105_ssc3_mtsr_pio3_7,
			.routing.ssc3.mrst = stx7105_ssc3_mrst_pio3_7,});

	stx7105_configure_usb(0, &(struct stx7105_usb_config) {
			.ovrcur_mode = stx7105_usb_ovrcur_active_low,
			.pwr_enabled = 0,
			.routing.usb0.ovrcur = stx7105_usb0_ovrcur_pio12_5,
			.routing.usb0.pwr = stx7105_usb0_pwr_pio12_6, });
	stx7105_configure_usb(1, &(struct stx7105_usb_config) {
			.ovrcur_mode = stx7105_usb_ovrcur_active_low,
			.pwr_enabled = 0,
			.routing.usb1.ovrcur = stx7105_usb1_ovrcur_pio14_6,
			.routing.usb1.pwr = stx7105_usb1_pwr_pio14_7, });

	if (bootmode > 0) {
		/* VIP18xx front panel AVR */
		stx7105_configure_ssc_spi(1, NULL);
		spi_register_board_info(
			&(struct spi_board_info){
				.modalias = "vip18xx_attiny48",
				.chip_select = VIP18XX_ATTINY_CS,
				.max_speed_hz = 1000000,
			}, 1);
	}

	/* Check strap to configure MII or RMII PHY configuration mode */
	gpio_request(VIP19X3_PHY_MODE, "phymode");
	gpio_direction_input(VIP19X3_PHY_MODE);
	mii_mode = gpio_get_value(VIP19X3_PHY_MODE);

	printk("PHY configuration mode: %s\n", mii_mode ? "MII" : "RMII");

	/* Disable phy when setting clock */
	gpio_request(VIP19X3_PHY_RESET, "phyreset");
	gpio_direction_output(VIP19X3_PHY_RESET, 1);

	if (mii_mode == 0) {
		/* Configure 50 Mhz PHY clock */
		struct clk *phy_clk = clk_get(NULL, "CLKA_ETH0_PHY");
		clk_set_rate(phy_clk, 50e6);
	}

	stx7105_configure_ethernet(0, &(struct stx7105_ethernet_config) {
			.mode = mii_mode ?
				stx7105_ethernet_mode_mii
				: stx7105_ethernet_mode_rmii,
			.ext_clk = mii_mode ? 1 : 0,
			.phy_bus = 0,
			.phy_addr = -1,
			.mdio_bus_data = &stmmac_mdio_bus, });

	/* Setup IR, we are not using LIRC but the same
	 * setup is needed for KreaTV driver */
	stx7105_configure_lirc(&(struct stx7105_lirc_config) {
			.rx_mode = stx7105_lirc_rx_mode_ir, });

	stx7105_configure_audio(&(struct stx7105_audio_config) {
			.spdif_player_output_enabled = 1, });

	if (bootmode == 0) {
		/* Flex NAND for vip19xx */
		nand_bank_data.csn = 1;
		stx7105_configure_nand(
			&(struct stm_nand_config) {
				.driver = stm_nand_flex,
				.nr_banks = 1,
				.banks = &nand_bank_data,
				.rbn.flex_connected = 1,
			});
	}
	else {
		/* AFM NAND for vip18xx */
		nand_bank_data.csn = 0;
		stx7105_configure_nand(
			&(struct stm_nand_config) {
				.driver = stm_nand_afm,
				.nr_banks = 1,
				.banks = &nand_bank_data,
			});
	}

	/* Configure PHY interrupt as active low. */
	set_irq_type(MDINT, IRQ_TYPE_LEVEL_LOW);

	return 0;
}
arch_initcall(device_init);

static void __iomem *vip19x3_ioport_map(unsigned long port, unsigned int size)
{
	BUG();
	return NULL;
}

struct sh_machine_vector mv_vip19x3 __initmv = {
	.mv_name		= "vip19x3",
	.mv_setup		= vip19x3_setup,
	.mv_nr_irqs		= NR_IRQS,
	.mv_ioport_map		= vip19x3_ioport_map,
};
