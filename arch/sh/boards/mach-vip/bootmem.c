/*
 * bootmem.c
 *
 * Copyright (c) 2008-2012 Motorola, Inc.
 * Copyright (c) 2012 Motorola Mobility LLC.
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
#include <linux/bpa2.h>
#include <linux/bootmem.h>
#include <linux/lmb.h>
#include <linux/proc_fs.h>

unsigned long dvr_bigphysarea_addition = 0;
unsigned long pip_bigphysarea_addition = 0;
unsigned long testapp_bigphysarea_addition = 0;

unsigned long stapi_mem_size = CONFIG_VIP_STAPI_MEMORY_SIZE;
unsigned long stapi_mem_start;
unsigned long gfx_mem_size = CONFIG_VIP_GFX_MEMORY_SIZE;
unsigned long gfx_mem_start;
unsigned long pip_mem_size = 0;
unsigned long hls_mem_size = 0;
unsigned long smoothstreaming_mem_size = 0;
unsigned long dtcp_mem_size = 0;

EXPORT_SYMBOL(stapi_mem_start);
EXPORT_SYMBOL(stapi_mem_size);
EXPORT_SYMBOL(gfx_mem_start);
EXPORT_SYMBOL(gfx_mem_size);

static unsigned long rblmem_address = 0x42000000;
static unsigned long rblmem_length = 384 * 1024;
static char* saved_rblmem = NULL;

static int __init early_setup_dvr_bigphysarea_addition(char *str)
{
	sscanf(str,"%d", &dvr_bigphysarea_addition);
	return 0;
}
early_param("dvr_bigphysarea_addition", early_setup_dvr_bigphysarea_addition);

static int __init early_setup_pip_bigphysarea_addition(char *str)
{
	sscanf(str, "%d", &pip_bigphysarea_addition);
	return 0;
}
early_param("pip_bigphysarea_addition", early_setup_pip_bigphysarea_addition);

static int __init early_setup_testapp_bigphysarea_addition(char *str)
{
	sscanf(str,"%d", &testapp_bigphysarea_addition);
	return 0;
}
early_param("testapp_bigphysarea_addition", early_setup_testapp_bigphysarea_addition);

static int __init early_setup_gfx_mem_size(char *str)
{
	sscanf(str,"0x%X", &gfx_mem_size);
	return 0;
}
early_param("gfx_mem_size", early_setup_gfx_mem_size);

static int __init early_setup_pip_mem_size(char *str)
{
	sscanf(str,"%d", &pip_mem_size);
	return 0;
}
early_param("pip_mem_size", early_setup_pip_mem_size);

static int __init early_setup_hls_mem_size(char *str)
{
	sscanf(str,"%d", &hls_mem_size);
	return 0;
}
early_param("hls_mem_size", early_setup_hls_mem_size);

static int __init early_setup_smoothstreaming_mem_size(char *str)
{
	sscanf(str,"%d", &smoothstreaming_mem_size);
	return 0;
}
early_param("smoothstreaming_mem_size", early_setup_smoothstreaming_mem_size);

static int __init early_setup_dtcp_mem_size(char *str)
{
	sscanf(str,"%d", &dtcp_mem_size);
	return 0;
}
early_param("dtcp_mem_size", early_setup_dtcp_mem_size);

static int __init early_setup_rblmem(char *str)
{
  if (sscanf(str,"0x%lx@0x%lx",
      &rblmem_length, &rblmem_address) != 2) {
    printk(KERN_WARNING "Invalid format of rblmem parameter, "
           "should be <length>@<address>\n");
  }
  return 0;
}
early_param("rblmem", early_setup_rblmem);

void __init bpa_init(void)
{
  struct bpa2_partition_desc partdesc = {
    .name   = "bigphysarea",
    .start  = 0,
    .size   = 0,
    .flags  = BPA2_NORMAL,
    .aka    = NULL,
  };

  if (dvr_bigphysarea_addition) {
    printk(KERN_NOTICE "BPA increased with %lu KiB for DVR\n",
           dvr_bigphysarea_addition * PAGE_SIZE / 1024);
  }
  if (pip_bigphysarea_addition) {
    printk(KERN_NOTICE "BPA increased with %lu KiB for PIP\n",
           pip_bigphysarea_addition * PAGE_SIZE / 1024);
  }
  if (testapp_bigphysarea_addition) {
    printk(KERN_NOTICE "BPA increased with %lu KiB for testapp\n",
           testapp_bigphysarea_addition * PAGE_SIZE / 1024);
  }

  partdesc.size = (CONFIG_VIP_BIGPHYSAREA_SIZE
                     + dvr_bigphysarea_addition
                     + pip_bigphysarea_addition
                     + testapp_bigphysarea_addition) << PAGE_SHIFT;

  bpa2_init(&partdesc, 1);
}

static int
proc_kreatv_mem(char *page, char **start, off_t off,
                int count, int *eof, void *data)
{
  int l = 0;
  l = snprintf(page, count, "Reserved API memory: 0x%08lx@0x%08lx",
               stapi_mem_size, stapi_mem_start);
  count -= l;
  if (gfx_mem_size > 0 && count > 0) {
    l += snprintf(page + l, count,
                  " 0x%08lx@0x%08lx", gfx_mem_size, gfx_mem_start);
  }
  return l;
}

static int
proc_mem_size(char *page, char **start, off_t off,
        int count, int *eof, void *data)
{
  return snprintf(page, count, "%lu", (unsigned long)data);
}

static int __init create_proc_files(void)
{
  unsigned long dvr_mem_size =
    dvr_bigphysarea_addition * PAGE_SIZE;
  if (!create_proc_read_entry("kreatv_mem", 0, NULL,
                              proc_kreatv_mem, NULL)
      || !create_proc_read_entry("dvr_mem_size", 0, NULL,
                                 proc_mem_size, (void*)dvr_mem_size)
      || !create_proc_read_entry("gfx_mem_size", 0, NULL,
                                 proc_mem_size, (void*)gfx_mem_size)
      || !create_proc_read_entry("hls_mem_size", 0, NULL,
                                 proc_mem_size, (void*)hls_mem_size)
      || !create_proc_read_entry("smoothstreaming_mem_size", 0, NULL,
                                 proc_mem_size,
                                 (void*)smoothstreaming_mem_size)
      || !create_proc_read_entry("dtcp_mem_size", 0, NULL,
                                 proc_mem_size, (void*)dtcp_mem_size)) {
    printk(KERN_ALERT "Unable to create boot memory proc files\n");
  }
  return 0;
}
late_initcall(create_proc_files);

void __init vip_reserve_memory(void)
{
  unsigned long min_top_size;
  unsigned long bank_size;
  int stapp_mode;
  int gfx_mem_on_top;
  int barriers_to_skip;
  unsigned long mem_top_address;
#ifdef CONFIG_BLK_KREATV_ROOTDISK
  extern unsigned long rootdisk_offset;
  extern unsigned long rootdisk_size;
  extern char rootdisk_type;
#endif

  /*
    Reserve STAPI memory partitions.

    Put GFX memory in a partition of its own to avoid 64 MiB
    barriers which are causing problems for some HW components
    that are working in 26 bit addressing mode.

    Bootloader is reserving 10 MiB at the top of memory for splash etc.

    The GFX mem normally is put in the top of the fourth 64 MiB block
    and STAPI memory in the top of the third. If GFX mem < 10 MiB this
    behavior is swapped to make sure the kernel isn't overwriting the
    bootsplash put in memory by the bootloader. If STAPI memory is
    bigger than 64 MiB it will make use of memory from two 64 MiB blocks
    while the GFX still will be in another block.
  */

  min_top_size = 10 * 1024 * 1024;
  bank_size = 64 * 1024 * 1024;
  stapp_mode = testapp_bigphysarea_addition > 0;
  gfx_mem_on_top = 1;
  barriers_to_skip = 1;

  /* Add memory for PiP support */
  stapi_mem_size += pip_mem_size;

  /* Add memory for HLS and Smooth Streaming support.
     The two features do not use STAPI memory simultaneously, so only the
     bigger memory size of the two is reserved here.
   */
  stapi_mem_size += max(hls_mem_size, smoothstreaming_mem_size);

  /* Add memory for DTCP-IP support */
  stapi_mem_size += dtcp_mem_size;

  if (stapp_mode) {
    /* ST testapp use a single 128 MiB partition. */
    stapi_mem_size = 128 * 1024 * 1024;
    gfx_mem_size = 0;
  }

  mem_top_address = (unsigned long)__MEMORY_START + __MEMORY_SIZE;

  /* Reserve one page for MES keys in low power mode on STiH207 */
  if (memory_end - memory_start <= __MEMORY_SIZE) {
    /* MES reservation inside STAPI/GFX mem, which must be pushed away */
    mem_top_address -= PAGE_SIZE;
  }
  lmb_reserve((unsigned long)__MEMORY_START + (memory_end - memory_start)
        - PAGE_SIZE, PAGE_SIZE);

  if (gfx_mem_size >= min_top_size) {
    gfx_mem_on_top = 1;
    barriers_to_skip = 1;
  }
  else {
    gfx_mem_on_top = 0;
    barriers_to_skip = (stapi_mem_size + bank_size - 1) / bank_size;
  }

  if (gfx_mem_on_top) {
    gfx_mem_start = mem_top_address - gfx_mem_size;
    stapi_mem_start = mem_top_address - barriers_to_skip * bank_size - stapi_mem_size;
  }
  else {
    stapi_mem_start = mem_top_address - stapi_mem_size;
    gfx_mem_start = mem_top_address - barriers_to_skip * bank_size - gfx_mem_size;
  }

  lmb_reserve(stapi_mem_start, stapi_mem_size);
  if (gfx_mem_size > 0) {
    lmb_reserve(gfx_mem_start, gfx_mem_size);
  }

#ifdef CONFIG_CPU_SUBTYPE_STX7108
  /* Reserve all LMI1 memory for STAPI */
  lmb_reserve(0x80000000, 128 * 1024 * 1024);
#endif
  /* Reserve memory for the HOM marker and KreaTV RBL */
  lmb_reserve(rblmem_address, rblmem_length);

  if (stapp_mode) {
    printk(KERN_NOTICE "ST Application mode, do not use this kernel with KreaTV\n");
  }
  printk(KERN_NOTICE "Reserve %lu KiB for STAVMEM (%lu KiB for graphics)\n",
         (stapi_mem_size + gfx_mem_size) / 1024, gfx_mem_size / 1024);

#ifdef CONFIG_BLK_KREATV_ROOTDISK
  if (rootdisk_type == 'm'
      && rootdisk_offset != 0
      && rootdisk_size != 0) {
    unsigned long rootdisk_mem_start = __MEMORY_START
      + (rootdisk_offset & ~PAGE_OFFSET);
    unsigned long rootdisk_mem_size =
      ALIGN(rootdisk_size, PAGE_SIZE);
    if (rootdisk_mem_start + rootdisk_mem_size > stapi_mem_start
        || rootdisk_mem_start + rootdisk_mem_size > gfx_mem_start) {
      printk(KERN_ALERT "KreaTV rootdisk is overlapping STAVMEM partition\n");
      panic("Overlapping memory areas");
    }
    else {
      printk(KERN_DEBUG "Reserve memory for KreaTV rootdisk\n");
      lmb_reserve(rootdisk_mem_start, rootdisk_mem_size);
    }
  }
#endif
}
