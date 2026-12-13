static const struct platform platform_giulia = {
	.name = "giulia",
	.io_base = 0x00400000, .io_size = 0x3FC00000,
	.gic_dist = 0x17100000, .gic_redist = 0x17180000,
	.uart = 0,
	.log_other_cpu = 1,
	.cores = 8, .core_mpidr = {0x0,0x100,0x200,0x300,0x400,0x500,0x600,0x700},
	.small_cores = 0x3,
	.fb_base = 0xD5100000,
};
