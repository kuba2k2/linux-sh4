/*
 * -------------------------------------------------------------------------
 * <linux_root>/arch/sh/kernel/cpu/sh4/suspend-stx7141.c
 * -------------------------------------------------------------------------
 * Copyright (C) 2009  STMicroelectronics
 * Author: Francesco M. Virlinzi  <francesco.virlinzi@st.com>
 *
 * May be copied or modified under the terms of the GNU General Public
 * License V.2 ONLY.  See linux/COPYING for more information.
 *
 * ------------------------------------------------------------------------- */

#include <linux/init.h>
#include <linux/suspend.h>
#include <linux/errno.h>
#include <linux/time.h>
#include <linux/delay.h>
#include <linux/irqflags.h>
#include <linux/stm/pm.h>
#include <linux/stm/sysconf.h>
#include <asm/system.h>
#include <asm/io.h>
#include <asm/pm.h>
#include <asm/irq-ilc.h>

#ifdef CONFIG_PM_DEBUG
#include <linux/stm/pio.h>
#endif

#include "soc-stx7141.h"

#define _SYS_STA(x)		(4 * (x) + 0x8)
#define _SYS_CFG(x)		(4 * (x) + 0x100)

/* *************************
 * STANDBY INSTRUCTION TABLE
 * *************************
 */
static unsigned long stx7141_standby_table[] __cacheline_aligned = {
/* reduces the st40 frequency */
CLK_POKE(CKGA_OSC_DIV_CFG(4), 0x1f),
/* reduces the clk_ic */
CLK_POKE(CKGA_OSC_DIV_CFG(0x0), 0x1f),

CLK_POKE(CKGA_OSC_DIV_CFG(10), 29),/* clk_ic_if_100 @ 1 MHz to be safe for lirc */
/* 2. Move all the clock on OSC */
CLK_POKE(CKGA_CLKOPSRC_SWITCH_CFG(0x0), 0),

 /* END. */
_END(),

DATA_LOAD(0x0),
CLK_STORE(CKGA_CLKOPSRC_SWITCH_CFG(0x0)),
DATA_LOAD(0x1),
CLK_STORE(CKGA_OSC_DIV_CFG(0x0)),
DATA_LOAD(0x2),
CLK_STORE(CKGA_OSC_DIV_CFG(10)),
 /* END. */
_END()
};

/* *********************
 * MEM INSTRUCTION TABLE
 * *********************
 */
static unsigned long stx7141_mem_table[] __cacheline_aligned = {
/* 1. Enables the DDR self refresh mode */
SYS_OR_LONG(_SYS_CFG(38), (1 << 20)),
/* waits until the ack bit is zero */
SYS_WHILE_NEQ(_SYS_STA(4), 1, 1),
/* Disable the analogue input buffers of the pads */
SYS_OR_LONG(_SYS_CFG(12), (1 << 10)),
/* Disable the clock output */
SYS_AND_LONG(_SYS_CFG(4), ~(1 << 2)),
/* 1.1 Turn-off the ClockGenD */
SYS_OR_LONG(_SYS_CFG(11), (1 << 12)),
/* wait clock gen lock */
SYS_WHILE_NEQ(_SYS_STA(3), 1, 1),

/* reduces OSC_st40 */
CLK_POKE(CKGA_OSC_DIV_CFG(4), 0x1f),
/* reduces OSC_clk_ic */
CLK_POKE(CKGA_OSC_DIV_CFG(0x0), 0x1f),
/* reduces OSC_clk_ic_if_200 */
CLK_POKE(CKGA_OSC_DIV_CFG(17), 0x1f),

CLK_POKE(CKGA_OSC_DIV_CFG(10), 29),/* clk_ic_if_100 @ 1 MHz to be safe for lirc */
/* 2. Move all the clock on OSC */
CLK_POKE(CKGA_CLKOPSRC_SWITCH_CFG(0x0), 0x0),
CLK_POKE(CKGA_CLKOPSRC_SWITCH_CFG(0x1), 0x0),
/* PLLs in power down */
CLK_OR_LONG(CKGA_POWER_CFG, 0x3),
 /* END. */
_END(),

/* Turn-on the PLLs */
CLK_AND_LONG(CKGA_POWER_CFG, ~3),
/* Wait PLLs lock */
CLK_WHILE_NEQ(CKGA_PLL0_CFG, CKGA_PLL0_CFG_LOCK, CKGA_PLL0_CFG_LOCK),
CLK_WHILE_NEQ(CKGA_PLL1_CFG, CKGA_PLL1_CFG_LOCK, CKGA_PLL1_CFG_LOCK),

SYS_AND_LONG(_SYS_CFG(12), ~(1 << 10)),
/* 1. Turn-on the LMI ClocksGenD */
SYS_AND_LONG(_SYS_CFG(11), ~(1 << 12)),
/* Wait LMI ClocksGenD lock */
SYS_WHILE_NEQ(_SYS_STA(3), 1, 0),
/* Enable clock ouput */
SYS_OR_LONG(_SYS_CFG(4), (1 << 2)),
/* Reset LMI Pad logic */
SYS_OR_LONG(_SYS_CFG(11), (1 << 27)),
/* 2. Disables the DDR self refresh mode */
SYS_AND_LONG(_SYS_CFG(38), ~(1 << 20)),
/* waits until the ack bit is zero */
SYS_WHILE_NEQ(_SYS_STA(4), 1, 0),

DATA_LOAD(0x0),
CLK_STORE(CKGA_CLKOPSRC_SWITCH_CFG(0x0)),

DATA_LOAD(0x1),
CLK_STORE(CKGA_CLKOPSRC_SWITCH_CFG(0x1)),

DATA_LOAD(0x2),
CLK_STORE(CKGA_OSC_DIV_CFG(0x0)),

DATA_LOAD(0x3),
CLK_STORE(CKGA_OSC_DIV_CFG(10)),

DATA_LOAD(0x4),
CLK_STORE(CKGA_OSC_DIV_CFG(17)),
_DELAY(),
_DELAY(),
_DELAY(),
_END()
};

static unsigned long stx7141_wrt_table[5] __cacheline_aligned;


#define LMI_BASE		0xFE901000
#define   LMI_APPD(bank)	(0x1000 * (bank) + 0x14 + LMI_BASE)
static unsigned long saved_gplmi_appd[0];

static int stx7141_suspend_prepare(suspend_state_t state)
{
	if (state == PM_SUSPEND_STANDBY) {
		stx7141_wrt_table[0] = /* swith config */
		   ioread32(CLOCKGENA_BASE_ADDR + CKGA_CLKOPSRC_SWITCH_CFG(0));
		stx7141_wrt_table[1] = /* clk_ic */
		   ioread32(CLOCKGENA_BASE_ADDR + CKGA_OSC_DIV_CFG(0));
		stx7141_wrt_table[2] = /* clk_ic_if_100 */
		    ioread32(CLOCKGENA_BASE_ADDR + CKGA_OSC_DIV_CFG(10));
	} else {
		stx7141_wrt_table[0] = /* swith config */
		   ioread32(CLOCKGENA_BASE_ADDR + CKGA_CLKOPSRC_SWITCH_CFG(0));
		stx7141_wrt_table[1] = /* swith config */
		   ioread32(CLOCKGENA_BASE_ADDR + CKGA_CLKOPSRC_SWITCH_CFG(1));
		stx7141_wrt_table[2] = /* clk_ic */
		   ioread32(CLOCKGENA_BASE_ADDR + CKGA_OSC_DIV_CFG(0));
		stx7141_wrt_table[3] = /* clk_ic_if_100 */
		    ioread32(CLOCKGENA_BASE_ADDR + CKGA_OSC_DIV_CFG(10));
		stx7141_wrt_table[4] = /* clk_ic_if_200 */
		    ioread32(CLOCKGENA_BASE_ADDR + CKGA_OSC_DIV_CFG(17));
	}

       /* save the current APPD setting*/
       saved_gplmi_appd[0] = ioread32(LMI_APPD(0));
       /* disable the APPD */
       iowrite32(0x0, LMI_APPD(0));

	return 0;
}

static int stx7141_suspend_finish(suspend_state_t state)
{
       /* restore the APPD */
       iowrite32(saved_gplmi_appd[0], LMI_APPD(0));
       return 0;
}

static unsigned long stx7141_iomem[] __cacheline_aligned = {
		stx7141_wrt_table,
		CLOCKGENA_BASE_ADDR,
		0,	/* clock Gen B unused */
		SYSCONF_BASE_ADDR
};

static int stx7141_evttoirq(unsigned long evt)
{
	return ((evt == 0xa00) ? ilc2irq(evt) : evt2irq(evt));
}

static struct sh4_suspend_t stx7141_suspend __cacheline_aligned = {
	.iobase = stx7141_iomem,
	.ops.prepare = stx7141_suspend_prepare,
	.ops.finish = stx7141_suspend_finish,
	.evt_to_irq = stx7141_evttoirq,

	.stby_tbl = (unsigned long)stx7141_standby_table,
	.stby_size = DIV_ROUND_UP(ARRAY_SIZE(stx7141_standby_table) *
			sizeof(long), L1_CACHE_BYTES),

	.mem_tbl = (unsigned long)stx7141_mem_table,
	.mem_size = DIV_ROUND_UP(ARRAY_SIZE(stx7141_mem_table) * sizeof(long),
			L1_CACHE_BYTES),
	.wrt_tbl = (unsigned long)stx7141_wrt_table,
	.wrt_size = DIV_ROUND_UP(ARRAY_SIZE(stx7141_wrt_table) * sizeof(long),
			L1_CACHE_BYTES),
};

static int __init suspend_platform_setup()
{
	struct sysconf_field *sc;
#if defined(CONFIG_PM_DEBUG)
	struct stpio_pin *pin;
	/* route the sh4/2  clock frequenfy */
	pin = stpio_request_set_pin(3, 2, "clkA dbg", STPIO_ALT_OUT, 1);
	if (pin) {
		iowrite32(0xc, CLOCKGENA_BASE_ADDR + CKGA_CLKOBS_MUX1_CFG);
		sc = sysconf_claim(SYS_CFG, 19, 22, 23, "clkA dbg");
		if (sc)
			sysconf_write(sc, 11);
		else {
			printk(KERN_ERR
			   "Not able to acquire the sysconf 19 [22,23]\n");
			stpio_free_pin(pin);
		}
	} else
		printk(KERN_ERR
			"Not able to route the ClkA on external pin\n");
#endif

	sc = sysconf_claim(SYS_STA, 4, 0, 0, "pm");
	sc = sysconf_claim(SYS_STA, 3, 0, 0, "pm");
	sc = sysconf_claim(SYS_CFG, 4, 2, 2, "pm");
	sc = sysconf_claim(SYS_CFG, 11, 12, 12, "pm");
	sc = sysconf_claim(SYS_CFG, 11, 27, 27, "pm");
	sc = sysconf_claim(SYS_CFG, 12, 10, 10, "pm");
	sc = sysconf_claim(SYS_CFG, 38, 20, 20, "pm");

	return sh4_suspend_register(&stx7141_suspend);
}

late_initcall(suspend_platform_setup);
