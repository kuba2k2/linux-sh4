/*---------------------------------------------------------------------------
* /include/linux/stm/lpm.h
* Copyright (C) 2011 STMicroelectronics Limited
* Contributor:Francesco Virlinzi <francesco.virlinzi@st.com>
* Author:Pooja Agarwal <pooja.agarwal@st.com>
* Author:Udit Kumar <udit-dlh.kumar@st.cm>
* May be copied or modified under the terms of the GNU General Public
* License.  See linux/COPYING for more information.
*----------------------------------------------------------------------------
*/
#ifndef __LPM_H
#define __LPM_H

#include <linux/rtc.h>

/*
* stm_lpm_wakeup_devices
*
* Define wakeup devices
* One bit for each wakeup device
*/

enum stm_lpm_wakeup_devices{
	STM_LPM_WAKEUP_IR = 1<<0,
	STM_LPM_WAKEUP_CEC = 1<<1,
	STM_LPM_WAKEUP_FRP = 1<<2,
	STM_LPM_WAKEUP_WOL = 1<<3,
	STM_LPM_WAKEUP_RTC = 1<<4,
	STM_LPM_WAKEUP_ASC = 1<<5,
	STM_LPM_WAKEUP_NMI = 1<<6,
	STM_LPM_WAKEUP_HPD = 1<<7,
	STM_LPM_WAKEUP_PIO = 1<<8,
	STM_LPM_WAKEUP_EXT = 1<<9
};

/*
* stm_lpm_reset_type
*
* Define reset type
* SOC reset or SBC reset
* Boot reset is SBC will reset and stay in bootloader
*/
enum stm_lpm_reset_type{
	STM_LPM_SOC_RESET = 0,
	STM_LPM_SBC_RESET = 1<<0,
	STM_LPM_BOOT_RESET = 1<<1
};

/*
* stm_lpm_sbc_state
*
* Define state of SBC software
* STM_LPM_SBC_BOOT - SBC waiting in bootloader
* STM_LPM_SBC_WAIT - SBC waiting for host to ready
* STM_LPM_SBC_RUNNING - SBC is running
* STM_LPM_SBC_STANDBY - Entering into standby
*/

enum stm_lpm_sbc_state{
	STM_LPM_SBC_BOOT = 1,
	STM_LPM_SBC_WAIT = 3,
	STM_LPM_SBC_RUNNING = 4,
	STM_LPM_SBC_STANDBY = 5
};

/*
* stm_lpm_version
*
* Defines the version information of stlpm driver and SBC firmware
* This has three fields
* Protocol version (Major, Minor)
* version (major, minor and patch) and
* build information (day, month and year)
*/
struct stm_lpm_version{
	char major_comm_protocol;
	char minor_comm_protocol;
	char major_soft;
	char minor_soft;
	char patch_soft;
	char month;
	char day;
	char year;
};

/*
* stm_lpm_fp_setting
*
* Defines the frontpanel display settings
* owner when 0 - SBC firmware will owner in standby
* owner when 1 - SBC firmwware always owner frontpanel display
* owner when 2 - Host will always own front panel
* am_pm when 0 clock will be displayed in 24 hrs format
*/
struct stm_lpm_fp_setting{
	char owner;
	char am_pm;
	char brightness;
};

/*
* stm_lpm_pio_level
*
* Define level of PIO High ot LOW
* STM_LPM_PIO_LOW indicate power off/IT will be generated when goes low
* STM_LPM_PIO_HIGH indicate power off/IT will be generated when goes high
*/

enum stm_lpm_pio_level{
	STM_LPM_PIO_LOW = 0,
	STM_LPM_PIO_HIGH = 1 << 7
};

/*
* stm_lpm_pio_direction
*
* Define direction of PIO input or output
*/
enum stm_lpm_pio_direction{
	STM_LPM_PIO_INPUT = 0,
	STM_LPM_PIO_OUTPUT = 1<<5
};

/*
* stm_lpm_pio_use
*
* Define use of PIO - power control, MDINT, wakeup(normal gpio for wakeup)
*/

enum stm_lpm_pio_use{
	STM_LPM_PIO_POWER = 1,
	STM_LPM_PIO_ETH_MDINT = 2,
	STM_LPM_PIO_WAKEUP = 3,
	STM_LPM_PIO_EXT_IT = 4,
	STM_LPM_PIO_OTHER = 5,
};

/*
* stm_lpm_pio_setting
*
* Defines pio configutaion
*/

struct stm_lpm_pio_setting{
	enum stm_lpm_pio_level pio_level;
	char interrupt_enabled; /* This is valid if PIO is used as interrupt*/
	enum stm_lpm_pio_direction pio_direction;
	enum stm_lpm_pio_use  pio_use;
	char pio_bank;
	char pio_pin;
};

/*
* stm_lpm_adv_feature_name
* Define advance features of SBC firmware
* external Vcore, Internal voltage detect, external clocking, RTC source
* and wakeup trigerrs
*/

enum stm_lpm_adv_feature_name{
	STM_LPM_USE_EXT_VCORE = 1,
	STM_LPM_USE_INT_VOLT_DETECT = 2,
	STM_LPM_EXT_CLOCK = 3,
	STM_LPM_RTC_SOURCE = 4,
	STM_LPM_WU_TRIGGERS = 5,
};

/*
* stm_lpm_adv_feature
* Define SBC advance feature
* feature_name is selected feature
* feature_parameter is parameter for selected feature
*
* when features is STM_LPM_USE_EXT_VCORE, parameter 0 means Internal Vcore
* parmeter 1 means extenal Vcore
*
* when feature is STM_LPM_USE_INT_VOLT_DETECT , in Parameter[0] specify voltage
* to detect use voltage*10 i.e for 3.3V use 33 and for 3.0V use 30
*
* When feature is STM_LPM_EXT_CLOCK  in parameter[0] use 1 for EXTERNAL,
* use 2 for AGC_EXTERNAL and 3 for Track_32K
*
* When feature is STM_LPM_RTC_SOURCE in parameter[0] use 1 for RTC_32K_TCXO
* and  2 for RTC_32K_OSC
*
* When feature is STM_LPM_WU_TRIGGERS in parameter[0-1] use enabled wakeup
* triggger's bit map  as specified in stm_lpm_wakeup_devices
*/

struct stm_lpm_adv_feature{
	enum stm_lpm_adv_feature_name feature_name;
	unsigned char feature_parameter[2];
};

/* defines  MAX depth for IR FIFO */
#define MAX_IR_FIFO_DEPTH 64

/*
* stm_lpm_ir_fifo
* Define data associated with IR IP mark and symbol
*/
struct stm_lpm_ir_fifo{
	u16 mark;
	u16 symbol;
};

/*
* stm_lpm_ir_key
* Define data associated with IR key
* key number (key_index)
* mark and symbol array to represent that key
* num of mark/symol patterns, Max value is 64
*/

struct stm_lpm_ir_key{
	u8 key_index;
	u8 num_patterns;
	struct  stm_lpm_ir_fifo fifo[MAX_IR_FIFO_DEPTH];
};


/*
* stm_lpm_ir_keyinfo
* Define Ir key and IR protocol specific data
* ir_id when device to use 0 for first IR device and 0x80 for first UHF device
* time_period and time_out protocol specific data
* tolerance variance from default values and , Default is 10%
* ir_key key information
*/
struct stm_lpm_ir_keyinfo{
	u8 ir_id;
	u16 time_period;
	u16 time_out;
	u8 tolerance;
	struct stm_lpm_ir_key ir_key;
};

int stm_lpm_configure_wdt(u16 time_in_ms);

int stm_lpm_get_fw_state(enum stm_lpm_sbc_state *fw_state);

int stm_lpm_get_wakeup_device(enum stm_lpm_wakeup_devices *wakeupdevice);

int stm_lpm_get_wakeup_info(enum stm_lpm_wakeup_devices *wakeupdevice,
	int *validsize, int datasize, char  *data) ;

int stm_lpm_get_version(struct stm_lpm_version *drv_ver,
	struct stm_lpm_version *fw_ver);

int stm_lpm_reset(enum stm_lpm_reset_type reset_type);

int stm_lpm_setup_fp(struct stm_lpm_fp_setting *fp_setting);


int stm_lpm_setup_ir(u8 num_keys, struct stm_lpm_ir_keyinfo *keys);

int stm_lpm_set_rtc(struct rtc_time *new_rtc);

int stm_lpm_set_wakeup_device(u16  wakeup_devices);

int stm_lpm_set_wakeup_time(u32 timeout);

int stm_lpm_setup_pio(struct stm_lpm_pio_setting *pio_setting);

int stm_lpm_setup_keyscan(u16 key_data);

int stm_lpm_set_adv_feature(u8 enabled, struct stm_lpm_adv_feature *feature);

int stm_lpm_get_adv_feature(unsigned char all_features, char *features);

#endif /*__LPM_H*/

