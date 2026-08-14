/*
 * arch/sh/boards/st/hdk7111/setup.c
 *
 * Copyright (C) 2008 STMicroelectronics Limited
 * Author: Stuart Menefy (stuart.menefy@st.com)
 *
 * May be copied or modified under the terms of the GNU General Public
 * License.  See linux/COPYING for more information.
 *
 * STMicroelectronics STx7111 HDK board support.
 */

#include <linux/init.h>
#include <linux/platform_device.h>
#include <linux/leds.h>
#include <linux/stm/pio.h>
#include <linux/stm/soc.h>
#include <linux/stm/emi.h>
#include <linux/stm/sysconf.h>
#include <linux/delay.h>
#include <linux/mtd/mtd.h>
#include <linux/mtd/physmap.h>
#include <linux/mtd/partitions.h>
#include <linux/mtd/nand.h>
#include <linux/stm/nand.h>
#include <linux/spi/spi.h>
#include <linux/spi/flash.h>
#include <linux/stm/soc_init.h>
#include <linux/phy.h>
#include <linux/gpio_keys.h>
#include <linux/input.h>
#include <asm/irq-ilc.h>
#include <asm/irl.h>
#include <asm/io.h>
#include "../common/common.h"

/* Whether the hardware supports NOR or NAND Flash depends on board setup
 * with RE22, RE26 installed and RE23, RE45 removed the setup is boot-from-NOR
 * with RE23, RE45 installed and RE22, RE26 removed the setup is boot-from-NAND
 */

static int ascs[2] __initdata = { 2, 3 };

static void __init hdk7111_setup(char** cmdline_p)
{
	printk("STMicroelectronics STx7111 HDK initialisation\n");

	stx7111_early_device_init();
	stx7111_configure_asc(ascs, 2, 0);
}

static struct plat_stm_pwm_data pwm_private_info = {
	.flags		= PLAT_STM_PWM_OUT0,
};

static struct plat_ssc_data ssc_private_info = {
	.capability  =
		ssc0_has(SSC_SPI_CAPABILITY) |
		ssc1_has(SSC_I2C_CAPABILITY) |
		ssc2_has(SSC_I2C_CAPABILITY) |
		ssc3_has(SSC_I2C_CAPABILITY),
};

static struct platform_device hdk7111_leds = {
	.name = "leds-gpio",
	.id = -1,
	.dev.platform_data = &(struct gpio_led_platform_data) {
		.num_leds = 1,
		.leds = (struct gpio_led[]) {
			{
				.name = "HB red",
                                .default_trigger = "heartbeat",
				.gpio = stpio_to_gpio(3, 0),
			},
		},
	},
};

static struct gpio_keys_button hdk7111_buttons[] = {
        {
                .code = BTN_0,
                .gpio = stpio_to_gpio(6, 4),
                .desc = "SW1",
        },
        {
                .code = BTN_1,
                .gpio = stpio_to_gpio(6, 5),
                .desc = "SW2",
        },
        {
                .code = BTN_2,
                .gpio = stpio_to_gpio(6, 6),
                .desc = "SW3",
        },
};

static struct gpio_keys_platform_data hdk7111_button_data = {
        .buttons = hdk7111_buttons,
        .nbuttons = ARRAY_SIZE(hdk7111_buttons),
};

static struct platform_device hdk7111_button_device = {
        .name = "gpio-keys",
        .id = -1,
        .num_resources = 0,
        .dev = {
                .platform_data = &hdk7111_button_data,
        }
};

static struct mtd_partition mtd_parts_table[3] = {
	{
		.name = "Boot firmware",
		.size = 0x00040000,
		.offset = 0x00000000,
	}, {
		.name = "Kernel",
		.size = 0x00100000,
		.offset = 0x00040000,
	}, {
		.name = "Root FS",
		.size = MTDPART_SIZ_FULL,
		.offset = 0x00140000,
	}
};

static struct physmap_flash_data hdk7111_physmap_flash_data = {
	.width		= 2,
	.nr_parts	= ARRAY_SIZE(mtd_parts_table),
	.parts		= mtd_parts_table
};

static struct platform_device hdk7111_physmap_flash = {
	.name		= "physmap-flash",
	.id		= -1,
	.num_resources	= 1,
	.resource	= (struct resource[]) {
		{
			.start		= 0x00000000,
			.end		= 64*1024*1024 - 1,
			.flags		= IORESOURCE_MEM,
		}
	},
	.dev		= {
		.platform_data	= &hdk7111_physmap_flash_data,
	},
};

/* Configuration for Serial Flash */
static struct mtd_partition serialflash_partitions[] = {
        {
                .name = "SFLASH_1",
                .size = 0x00080000,
                .offset = 0,
        }, {
                .name = "SFLASH_2",
                .size = MTDPART_SIZ_FULL,
                .offset = MTDPART_OFS_NXTBLK,
        },
};

static struct flash_platform_data serialflash_data = {
        .name = "m25p80",
        .parts = serialflash_partitions,
        .nr_parts = ARRAY_SIZE(serialflash_partitions),
        .type = "m25p64",
};

static struct spi_board_info spi_serialflash[] =  {
        {
                .modalias       = "m25p80",
                .bus_num        = 8,
                .chip_select    = spi_set_cs(6, 7),
                .max_speed_hz   = 500000,
                .platform_data  = &serialflash_data,
                .mode           = SPI_MODE_3,
        },
};

static struct platform_device spi_pio_device[] = {
        {
                .name           = "spi_st_pio",
                .id             = 8,
                .num_resources  = 0,
                .dev            = {
                        .platform_data =
                                &(struct ssc_pio_t) {
                                        .pio = {{2, 0}, {2, 1}, {2, 2} },
                                },
                },
        },
};

/* Configuration for NAND Flash */
static struct mtd_partition nand_parts[] = {
        {
                .name   = "NAND root",
                .offset = 0,
                .size   = 0x00800000
        }, {
                .name   = "NAND home",
                .offset = MTDPART_OFS_APPEND,
                .size   = MTDPART_SIZ_FULL
        },
};

static struct plat_stmnand_data nand_config = {
        /* STM_NAND_EMI data */
        .emi_withinbankoffset   = 0,
        .rbn_port               = -1,
        .rbn_pin                = -1,

        .timing_data = &(struct nand_timing_data) {
                .sig_setup      = 50,           /* times in ns */
                .sig_hold       = 50,
                .CE_deassert    = 0,
                .WE_to_RBn      = 100,
                .wr_on          = 10,
                .wr_off         = 40,
                .rd_on          = 10,
                .rd_off         = 40,
                .chip_delay     = 50,           /* in us */
        },
        .flex_rbn_connected     = 1,
};

/* Platform data for STM_NAND_EMI/FLEX/AFM. */
static struct platform_device nand_device =
STM_NAND_DEVICE("stm-nand-flex", 2, &nand_config,
                nand_parts, ARRAY_SIZE(nand_parts), NAND_USE_FLASH_BBT);


static struct stpio_pin *phy_reset_pin;

static int hdk7111_phy_reset(void *bus)
{
        stpio_set_pin(phy_reset_pin, 0);
        udelay(100);
        stpio_set_pin(phy_reset_pin, 1);

	return 1;
}

static struct plat_stmmacphy_data phy_private_data = {
	/* SMSC LAN 8700 */
	.bus_id = 0,
	.phy_addr = -1,
	.phy_mask = 0,
	.interface = PHY_INTERFACE_MODE_MII,
	.phy_reset = &hdk7111_phy_reset,
};

static struct platform_device hdk7111_phy_device = {
	.name		= "stmmacphy",
	.id		= 0,
	.num_resources	= 1,
	.resource	= (struct resource[]) {
		{
			.name	= "phyirq",
			.start	= -1,/*FIXME*/
			.end	= -1,
			.flags	= IORESOURCE_IRQ,
		},
	},
	.dev = {
		.platform_data = &phy_private_data,
	}
};

static struct pci_config_data  pci_config = {
	.pci_irq = {PCI_PIN_DEFAULT, PCI_PIN_UNUSED, PCI_PIN_UNUSED, PCI_PIN_UNUSED},
	.serr_irq = PCI_PIN_UNUSED,
	.idsel_lo = 30,
	.idsel_hi = 30,
	.req_gnt = {PCI_PIN_DEFAULT, PCI_PIN_UNUSED, PCI_PIN_UNUSED, PCI_PIN_UNUSED},
	.pci_clk = 33333333,
	.pci_reset_gpio = -EINVAL, 
};

int pcibios_map_platform_irq(struct pci_dev *dev, u8 slot, u8 pin)
{
       /* We can use the standard function on this board */
       return  stx7111_pcibios_map_platform_irq(&pci_config, pin);
}

static struct platform_device *hdk7111_devices[] __initdata = {
	&hdk7111_leds,
	&hdk7111_physmap_flash,
        &hdk7111_button_device,
	&hdk7111_phy_device,
        &spi_pio_device[0],
};

/* Configuration based on Futarque-RC signals train. */
lirc_scd_t lirc_scd = {
	.code = 0x3FFFC028,
	.codelen = 0x1e,
	.alt_codelen = 0,
	.nomtime = 0x1f4,
	.noiserecov = 0,
};

static int __init device_init(void)
{
        u32 bank1_start;
        u32 bank2_start;
        struct sysconf_field *sc;
        u32 boot_mode;

        bank1_start = emi_bank_base(1);
        bank2_start = emi_bank_base(2);

        /* Configure FLASH according to boot device mode pins */
        sc = sysconf_claim(SYS_STA, 1, 16, 17, "boot_mode");
        boot_mode = sysconf_read(sc);
        if (boot_mode == 0x0)
                /* Default configuration */
                pr_info("Configuring FLASH for boot-from-NOR\n");
        else if (boot_mode == 0x1) {
                /* Swap NOR/NAND banks */
                pr_info("Configuring FLASH for boot-from-NAND\n");
                hdk7111_physmap_flash.resource[0].start = bank1_start;
                hdk7111_physmap_flash.resource[0].end = bank2_start - 1;
                nand_device.id = 0;
        }
        else if (boot_mode == 0x2) {
                pr_info("Configuring FLASH for boot-from-SERIAL\n");
#if (0)
                /* Cant predict whether we need to swap the banks at all
                 * if RE22 and RE26 are fitted (and RE23 and RE45 are abscent)
                 *  use this branch */
 
#else
                 /* if RE23 and RE45 are fitted (and RE22 and RE26 are abscent)
                  *  use this branch */
                hdk7111_physmap_flash.resource[0].start = bank1_start;
                hdk7111_physmap_flash.resource[0].end = bank2_start - 1;
                nand_device.id = 0;
#endif

        }

	stx7111_configure_pci(&pci_config);
	stx7111_configure_pwm(&pwm_private_info);
	stx7111_configure_ssc(&ssc_private_info);
	stx7111_configure_usb(1); /* Enable inverter */
        phy_reset_pin = stpio_request_set_pin(1, 6, "eth_phy_reset",
                                              STPIO_OUT, 1);
	stx7111_configure_ethernet(1, 0, 0, 0);
        stx7111_configure_lirc(&lirc_scd);
	stx7111_configure_nand(&nand_device);
        spi_register_board_info(spi_serialflash, ARRAY_SIZE(spi_serialflash));

	return platform_add_devices(hdk7111_devices, ARRAY_SIZE(hdk7111_devices));
}
arch_initcall(device_init);

static void __iomem *hdk7111_ioport_map(unsigned long port, unsigned int size)
{
	/* However picking somewhere safe isn't as easy as you might think.
	 * I used to use external ROM, but that can cause problems if you are
	 * in the middle of updating Flash. So I'm now using the processor core
	 * version register, which is guaranted to be available, and non-writable.
	 */
	return (void __iomem *)CCN_PVR;
}

static void __init hdk7111_init_irq(void)
{
}

struct sh_machine_vector mv_hdk7111 __initmv = {
       .mv_name                = "hdk7111",
       .mv_setup               = hdk7111_setup,
       .mv_nr_irqs             = NR_IRQS,
       .mv_init_irq            = hdk7111_init_irq,
       .mv_ioport_map          = hdk7111_ioport_map,
};
