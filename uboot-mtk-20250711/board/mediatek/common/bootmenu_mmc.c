// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2022 MediaTek Inc. All Rights Reserved.
 *
 * Author: Weijie Gao <weijie.gao@mediatek.com>
 */

#include "bootmenu_common.h"
#include "autoboot_helper.h"
#include <blk.h>
#include <env.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <part.h>
#include <failsafe/cprint.h>
#include "mmc_helper.h"
#include "bsp_conf.h"

static const struct data_part_entry mmc_parts[] = {
	{
		.name = "ATF BL2",
		.abbr = "bl2",
		.env_name = "bootfile.bl2",
		.validate = generic_validate_bl2,
		.write = generic_mmc_write_bl2,
	},
	{
		.name = "ATF FIP",
		.abbr = "fip",
		.env_name = "bootfile.fip",
		.validate = generic_validate_fip,
#ifdef CONFIG_MTK_DUAL_FIP
		.write = generic_mmc_write_dual_fip,
#else
		.write = generic_mmc_write_fip_uda,
#endif
		.post_action = UPGRADE_ACTION_CUSTOM,
		//.do_post_action = generic_invalidate_env,
	},
#if defined(CONFIG_MTK_FIP_SUPPORT) && !defined(CONFIG_MTK_DUAL_FIP)
	{
		.name = "BL31 of ATF FIP",
		.abbr = "bl31",
		.env_name = "bootfile.bl31",
		.validate = generic_validate_bl31,
		.write = generic_mmc_update_bl31,
		.post_action = UPGRADE_ACTION_CUSTOM,
	},
	{
		.name = "BL33 of ATF FIP",
		.abbr = "bl33",
		.env_name = "bootfile.bl33",
		.validate = generic_validate_bl33,
		.write = generic_mmc_update_bl33,
		.post_action = UPGRADE_ACTION_CUSTOM,
		//.do_post_action = generic_invalidate_env,
	},
#endif
#ifdef CONFIG_MTK_CHAINLOAD_BL
	{
		.name = "Next stage bootloader",
		.abbr = "nextbl",
		.env_name = "bootfile.nextbl",
		.validate = generic_validate_next_bl,
		.write = generic_mmc_write_next_bl,
	},
#endif
	{
		.name = "Firmware",
		.abbr = "fw",
		.env_name = "bootfile",
		.post_action = UPGRADE_ACTION_BOOT,
		.validate = generic_mmc_validate_fw,
		.write = generic_mmc_write_fw,
	},
	{
		.name = "Factory",
		.abbr = "factory",
		.env_name = "bootfile.factory",
		.write = generic_mmc_write_factory,
	},
#ifdef CONFIG_MTK_DUAL_BOOT_EMERG_IMAGE_UPGRADE
	{
		.name = "Emergency firmware",
		.abbr = "emergfw",
		.env_name = "bootfile.emergfw",
		.validate = generic_mmc_validate_fw,
		.write = generic_mmc_write_emerg_fw,
	},
#endif
	{
		.name = "Single image",
		.abbr = "simg",
		.env_name = "bootfile.simg",
		.write = generic_mmc_write_simg,
	},
	{
		.name = "Partition table",
		.abbr = "gpt",
		.env_name = "bootfile.gpt",
		.write = generic_mmc_write_gpt,
	}
};

void board_upgrade_data_parts(const struct data_part_entry **dpes, u32 *count)
{
	*dpes = mmc_parts;
	*count = ARRAY_SIZE(mmc_parts);
}

int board_boot_default(bool do_boot)
{
	return generic_mmc_boot_image(do_boot);
}

#ifdef CONFIG_MTK_CHAINLOAD_BL
int board_chainload_default(bool do_boot)
{
	return generic_mmc_boot_next_bl(do_boot);
}
#endif

static const struct bootmenu_entry mmc_bootmenu_entries[] = {
#ifdef CONFIG_MTK_AUTO_CHAINLOAD_BL
	{
		.desc = "Chainload next-stage bootloader (Default)",
		.cmd = "mtkchainload"
	},
	{
		.desc = "Startup system",
		.cmd = "mtkboardboot"
	},
#else
	{
		.desc = "Startup system (Default)",
		.cmd = "mtkboardboot"
	},
#endif
	{
		.desc = "Upgrade firmware",
		.cmd = "mtkupgrade fw"
	},
	{
		.desc = "Upgrade ATF BL2",
		.cmd = "mtkupgrade bl2"
	},
	{
		.desc = "Upgrade ATF FIP",
		.cmd = "mtkupgrade fip"
	},
#if defined(CONFIG_MTK_FIP_SUPPORT) && !defined(CONFIG_MTK_DUAL_FIP)
	{
		.desc = "  Upgrade ATF BL31 only",
		.cmd = "mtkupgrade bl31"
	},
	{
		.desc = "  Upgrade bootloader only",
		.cmd = "mtkupgrade bl33"
	},
#endif
	{
		.desc = "Upgrade partition table",
		.cmd = "mtkupgrade gpt"
	},
	{
		.desc = "Upgrade single image",
		.cmd = "mtkupgrade simg"
	},
#ifdef CONFIG_MTK_CHAINLOAD_BL
	{
		.desc = "Upgrade next-stage bootloader",
		.cmd = "mtkupgrade nextbl"
	},
#ifndef CONFIG_MTK_AUTO_CHAINLOAD_BL
	{
		.desc = "Chainload next-stage bootloader",
		.cmd = "mtkchainload"
	},
#endif
#endif
	{
		.desc = "Load image",
		.cmd = "mtkload"
	},
#ifdef CONFIG_MTK_WEB_FAILSAFE
	{
		.desc = "Start Web failsafe",
		.cmd = "httpd"
	},
#endif
#ifdef CONFIG_MTK_DUAL_BOOT_EMERG_IMAGE_UPGRADE
	{
		.desc = "Upgrade emergency firmware",
		.cmd = "mtkupgrade emergfw"
	},
#endif
	{
		.desc = "Change boot configuration",
		.cmd = "mtkbootconf"
	},
};

void board_bootmenu_entries(const struct bootmenu_entry **menu, u32 *count)
{
	*menu = mmc_bootmenu_entries;
	*count = ARRAY_SIZE(mmc_bootmenu_entries);
}

void default_boot_set_defaults(void *fdt)
{
	mmc_boot_set_defaults(fdt);
}

#ifdef CONFIG_MTK_BSPCONF_SUPPORT
int board_save_bsp_conf(const struct mtk_bsp_conf_data *bspconf, uint32_t index)
{
	return generic_mmc_update_bsp_conf(bspconf, index);
}
#endif


/*
 * Environment migration for boards that replace another bootloader.
 * Only the JDCloud RE-CP-03 build enters the branch (checked at run time via
 * CONFIG_DEFAULT_DEVICE_TREE, a compile-time constant per board).
 */
#define JDCLOUD_ENV_MARKER	"jdcloud_env_compat"

static void jdcloud_env_bootstrap(void)
{
	const char *bootcmd, *layout;
	int fit_layout;

	if (env_get(JDCLOUD_ENV_MARKER))
		return;

	bootcmd = env_get("bootcmd");

	if (bootcmd && strcmp(bootcmd, "glbtn ; mtkboardboot") &&
	    !env_get("jdcloud_bootcmd_bak"))
		env_set("jdcloud_bootcmd_bak", bootcmd);

	/*
	 * lgs' board_boot_default() boots "production" (FIT) only when this
	 * variable is 1 and "kernel" (legacy .bin) when it is 0.  Pin the FIT
	 * slot when missing so the same environment keeps booting the .itb even
	 * after flashing a vendored U-Boot back.
	 */
	if (!env_get("dual_boot.current_slot"))
		env_set("dual_boot.current_slot", "1");

	if (!bootcmd || strcmp(bootcmd, "glbtn ; mtkboardboot")) {
		printf("Environment migration: bootcmd = glbtn ; mtkboardboot (was: %s)\n",
		       bootcmd ? bootcmd : "<unset>");
		if (env_set("bootcmd", "glbtn ; mtkboardboot")) {
			printf("Warning: failed to update bootcmd\n");
			return;
		}
	}

	/*
	 * fdt_chosen() installs env bootargs as the kernel command line and
	 * CONFIG_MTK_FDT_BOOTARGS_FALLBACK is off, so pin the FIT root device
	 * only when the FIT layout is active.
	 */
	layout = env_get("boot_layout");
	fit_layout = (!layout || strcmp(layout, "legacy")) &&
		     (!env_get("dual_boot.current_slot") ||
		      strcmp(env_get("dual_boot.current_slot"), "0"));

	if (fit_layout &&
	    (!env_get("bootargs") || !strstr(env_get("bootargs"), "fit0"))) {
		printf("Environment migration: bootargs = root=/dev/fit0 rootwait\n");
		if (env_set("bootargs", "root=/dev/fit0 rootwait"))
			printf("Warning: failed to update bootargs\n");
	}

	if (!env_get("ipaddr"))
		env_set("ipaddr", "192.168.1.1");
	if (!env_get("netmask"))
		env_set("netmask", "255.255.255.0");

	env_set("bootdelay", "1");
	env_set(JDCLOUD_ENV_MARKER, "1");

	if (env_save())
		printf("Warning: failed to save the migrated environment\n");
}

static void jdcloud_boot_plan_report(void)
{
	const char *slot = env_get("dual_boot.current_slot");
	const char *layout = env_get("boot_layout");
	const char *args = env_get("bootargs");
	struct disk_partition dpart;
	struct blk_desc *desc;
	int has_p = -1, has_k = -1, has_r = -1;

	desc = blk_get_devnum_by_type(IF_TYPE_MMC, MMC_DEV_INDEX);
	if (desc) {
		has_p = part_get_info_by_name(desc, "production", &dpart);
		has_k = part_get_info_by_name(desc, "kernel", &dpart);
		has_r = part_get_info_by_name(desc, "rootfs", &dpart);
	}

	printf("boot-plan: slot=%s layout=%s bootargs=%s\n",
	       slot ? slot : "<unset>", layout ? layout : "<unset>",
	       args ? args : "<unset>");
	printf("boot-plan: production=%s kernel=%s rootfs=%s\n",
	       has_p >= 0 ? "present" : "MISSING",
	       has_k >= 0 ? "present" : "MISSING",
	       has_r >= 0 ? "present" : "MISSING");

	if (desc) {
		static u8 hdr[512] __attribute__((aligned(512)));

		if (!part_get_info_by_name(desc, "production", &dpart) &&
		    blk_dread(desc, dpart.start, 1, hdr) > 0)
			printf("boot-plan: production magic=%02x%02x%02x%02x\n",
			       hdr[0], hdr[1], hdr[2], hdr[3]);

		if (!part_get_info_by_name(desc, "kernel", &dpart) &&
		    blk_dread(desc, dpart.start, 1, hdr) > 0)
			printf("boot-plan: kernel magic=%02x%02x%02x%02x\n",
			       hdr[0], hdr[1], hdr[2], hdr[3]);
	}
}

int board_late_init(void)
{
	if (IS_ENABLED(CONFIG_MTK_BSPCONF_SUPPORT)) {
		generic_mmc_import_bsp_conf();
		import_bsp_conf_bl2(CONFIG_TEXT_BASE);
	}

#ifdef CONFIG_DEFAULT_DEVICE_TREE
	if (!strcmp(CONFIG_DEFAULT_DEVICE_TREE, "mt7986a-jdcloud_re-cp-03")) {
		jdcloud_env_bootstrap();
		jdcloud_boot_plan_report();
	}
#endif

	return 0;
}
