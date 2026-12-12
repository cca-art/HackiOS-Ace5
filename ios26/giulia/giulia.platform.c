/*
 * giulia (OnePlus Ace 5, PKG110, SM8650): paste next to platform_annibale in
 * xnuloader/platform_private.h and add &platform_giulia to platforms[].
 *
 * Values measured on the running device (its own device tree) and on our loader's
 * platform_giulia block, which has started this phone before:
 *   GICv3: dist 0x17100000, redist 0x17180000, 2 MiB of redistributors, stride 0x40000
 *   CPU nodes: reg 0x0 .. 0x700 (one cluster of eight, two slow ones at 0x0/0x100)
 *   framebuffer the UEFI reports: 0xD5100000
 */
static const struct platform platform_giulia = {
	.name = "giulia", .io_base = 0x00400000, .io_size = 0x3FC00000,
	.gic_dist = 0x17100000, .gic_redist = 0x17180000,
	.gic_redist_size = 0x200000, .gic_redist_stride = 0x40000,
	.uart = 0, .log_other_cpu = 1,
	.cores = 8, .core_mpidr = {0, 0x100, 0x200, 0x300, 0x400, 0x500, 0x600, 0x700},
	.small_cores = 0x03,
	.fb_base = 0xD5100000,
};
