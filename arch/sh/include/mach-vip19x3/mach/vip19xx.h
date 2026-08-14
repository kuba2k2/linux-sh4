/*
 * vip19xx.h
 *
 * Copyright (c) 2008 Motorola, Inc.
 * Copyright (c) 2011-2012 Motorola Mobility, Inc.
 * Copyright (c) 2012 Motorola Mobility LLC.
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

#ifndef ASM_SH_VIP19XX_H
#define ASM_SH_VIP19XX_H

#if defined(CONFIG_CPU_SUBTYPE_STX7108)
#define VIP19XX_EMI_CONFIG_BASE 0xFE900000
#elif defined(CONFIG_CPU_SUBTYPE_STX7105)
#define VIP19XX_EMI_CONFIG_BASE 0xFE700000
#else
#define VIP19XX_EMI_CONFIG_BASE 0x1A100000
#endif
#define VIP19XX_EMI_CONFIG_SIZE 0x00100000

#define VIP19XX_EMI_BANK_BASE(vbase,bank) ((vbase) + 0x100 + (bank) * 0x40)
#define VIP19XX_EMI_CFG_DATA0(vbase,bank) (VIP19XX_EMI_BANK_BASE(vbase,bank) + 0x00)
#define VIP19XX_EMI_CFG_DATA1(vbase,bank) (VIP19XX_EMI_BANK_BASE(vbase,bank) + 0x08)
#define VIP19XX_EMI_CFG_DATA2(vbase,bank) (VIP19XX_EMI_BANK_BASE(vbase,bank) + 0x10)
#define VIP19XX_EMI_CFG_DATA3(vbase,bank) (VIP19XX_EMI_BANK_BASE(vbase,bank) + 0x18)

#define VIP19XX_EMI_CFG_CSACTIVE      (0x3<<9)
#define VIP19XX_EMI_CFG_PORTSIZE_MASK (0x3<<3)
#define VIP19XX_EMI_CFG_PORTSIZE_16   (0x2<<3)

#define VIP19XX_EMI_ENABLE_CS(emi,bank) \
  writel((readl(VIP19XX_EMI_CFG_DATA0(emi, bank)) | VIP19XX_EMI_CFG_CSACTIVE), \
         VIP19XX_EMI_CFG_DATA0(emi, bank))
#define VIP19XX_EMI_DISABLE_CS(emi,bank) \
  writel((readl(VIP19XX_EMI_CFG_DATA0(emi, bank)) & ~VIP19XX_EMI_CFG_CSACTIVE), \
         VIP19XX_EMI_CFG_DATA0(emi, bank))

/* NOR flash */
#define VIP19XX_NOR_FLASH_BASE      0x00000000
#define VIP19XX_NOR_FLASH_SIZE      (4*1024*1024)
#define VIP19XX_NOR_FLASH_BANKWIDTH 2
#define VIP19XX_NOR_FLASH_FFS_SIZE  (7*64*1024)
#define VIP19XX_NOR_FLASH_EMI_BANK  0

/* NAND flash */
#define VIP19XX_NAND_FLASH_BASE     0x01000000
#define VIP19XX_NAND_FLASH_SIZE     1
#define VIP19XX_NAND_FLASH_EMI_BANK 1

#endif
