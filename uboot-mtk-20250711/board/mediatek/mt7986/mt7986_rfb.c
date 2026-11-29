// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2022 MediaTek Inc.
 * Author: Sam Shih <sam.shih@mediatek.com>
 */

#include <asm/io.h>
#include <asm/global_data.h>
#include <env.h>
#include <linux/kernel.h>
#include <linux/sizes.h>
#include <linux/string.h>
#include <linux/types.h>

DECLARE_GLOBAL_DATA_PTR;

int board_init(void)
{
	return 0;
}

#define	MT7986_BOOT_NOR		0
#define	MT7986_BOOT_SPIM_NAND	1
#define	MT7986_BOOT_EMMC	2
#define	MT7986_BOOT_SNFI_NAND	3

const char *mtk_board_rootdisk(void)
{
	switch ((readl(0x1001f6f0) & 0x300) >> 8) {
	case MT7986_BOOT_NOR:
		return "nor";

	case MT7986_BOOT_SPIM_NAND:
		return "spim-nand";

	case MT7986_BOOT_EMMC:
		return "emmc";

	case MT7986_BOOT_SNFI_NAND:
		return "sd";

	default:
		return "";
	}
}

ulong board_get_load_addr(void)
{
	if (gd->ram_size <= SZ_128M)
		return gd->ram_base;

	if (gd->ram_size <= SZ_256M)
		return gd->ram_top - SZ_64M;

	return gd->ram_base + SZ_256M;
}


const static struct {
	const char *name;
	const char *desc;
	int group;
} board_fit_conf_info[] = {
	{ "mt7986-rfb-emmc", "Image on eMMC", 0 },
	{ "mt7986-rfb-sd", "Image on SD", 0 },
	{ "mt7986-rfb-snfi-nand", "Image on SNFI-NAND", 0 },
	{ "mt7986-rfb-spim-nand", "Image on SPIM-NAND (UBI)", 0 },
	{ "mt7986-rfb-spim-nand-factory", "UBI \"factory\" volume config", -1 },
	{ "mt7986-rfb-spim-nand-nmbm", "Image on SPIM-NAND (NMBM)", 0 },
	{ "mt7986-rfb-spim-nor", "Image on SPI-NOR", 0 },
};

int mtk_board_get_fit_conf_info(const char *name, const char **retdesc)
{
	uint32_t i;

	for (i = 0; i < ARRAY_SIZE(board_fit_conf_info); i++) {
		if (!strcmp(name, board_fit_conf_info[i].name)) {
			(*retdesc) = board_fit_conf_info[i].desc;
			return board_fit_conf_info[i].group;
		}
	}

	(*retdesc) = NULL;
	return -1;
}

/*
 * Environment migration for boards that replace another bootloader.
 *
 * A stored environment written by a different U-Boot (for example a dual-boot
 * build that selected a FIT slot through its own variables) is still used after
 * this image is flashed, and its bootcmd may reference commands that do not
 * exist here.  Once per installation, point such an environment at the built-in
 * boot flow so both layouts stay reachable:
 *
 *   production      -> OpenWrt/ImmortalWrt FIT (.itb): kernel + DTB + rootfs
 *   kernel/rootfs   -> legacy image (.bin)
 *
 * mtkboardboot goes through board_boot_default() -> generic_mmc_boot_image(),
 * which tries "production" first (CONFIG_MTK_MMC_BOOT_PRODUCTION_FIRST) and
 * falls back to "kernel"; the boot_layout variable selects the other order.
 */
#define JDCLOUD_ENV_MARKER	"jdcloud_env_compat"

static void jdcloud_env_bootstrap(void)
{
	const char *bootcmd, *layout;
	int fit_layout;

	if (env_get(JDCLOUD_ENV_MARKER))
		return;

	bootcmd = env_get("bootcmd");

	/*
	 * Keep the previous bootcmd so switching back to another U-Boot (for
	 * example lgs' FIT build) can be undone with one setenv.
	 */
	if (bootcmd && strcmp(bootcmd, "glbtn ; mtkboardboot") &&
	    !env_get("jdcloud_bootcmd_bak"))
		env_set("jdcloud_bootcmd_bak", bootcmd);

	/*
	 * lgs' board_boot_default() picks "production" (mainline FIT) only when
	 * this variable is 1 and "kernel" (legacy .bin) when it is 0.  Pin the
	 * FIT slot when it is missing so the same environment keeps booting the
	 * .itb after flashing a vendored U-Boot back.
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
	 * fdt_chosen() (boot/fdt_support.c:386) installs env bootargs as the
	 * kernel command line, and CONFIG_MTK_FDT_BOOTARGS_FALLBACK is off in
	 * this build, so a foreign value (or none at all) would deny the FIT
	 * its root device.  Pin the OpenWrt/ImmortalWrt layout once.
	 */
	layout = env_get("boot_layout");
	fit_layout = (!layout || strcmp(layout, "legacy")) &&
		     (!env_get("dual_boot.current_slot") ||
		      strcmp(env_get("dual_boot.current_slot"), "0"));

	if (fit_layout && (!env_get("bootargs") || !strstr(env_get("bootargs"), "fit0"))) {
		printf("Environment migration: bootargs = root=/dev/fit0 rootwait\n");
		if (env_set("bootargs", "root=/dev/fit0 rootwait"))
			printf("Warning: failed to update bootargs\n");
	}

	/* Only the failsafe web UI needs these; keep whatever the user set. */
	if (!env_get("ipaddr"))
		env_set("ipaddr", "192.168.1.1");
	if (!env_get("netmask"))
		env_set("netmask", "255.255.255.0");

	env_set("bootdelay", "1");
	env_set(JDCLOUD_ENV_MARKER, "1");

	if (env_save())
		printf("Warning: failed to save the migrated environment\n");
}

int board_late_init(void)
{
#ifdef CONFIG_DEFAULT_DEVICE_TREE
	if (!strcmp(CONFIG_DEFAULT_DEVICE_TREE, "mt7986a-jdcloud_re-cp-03"))
		jdcloud_env_bootstrap();
#endif
	return 0;
}
