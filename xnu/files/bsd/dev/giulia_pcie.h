/*
 * The PCIe root complex of the Ace 5 (SM8650): step 1, its power, its clocks and its resets, and
 * a read of the controller's PARF block that used to reset the phone.
 *
 * dt: qcom,pcie@1c00000
 *   reg = <0x1c00000 0x3000>   parf
 *         <0x1c06000 0x2000>   phy
 *         <0x60000000 0xf1d>   dm_core (the DesignWare core's DBI)
 *         <0x60001000 0x1000>  iatu
 *         <0x60100000 0x100000> conf (ECAM)
 *   resets = <gcc 3 pcie_0_core_reset>, <gcc 6 pcie_0_phy_reset>
 *   clocks = <gcc 0x0b gcc_cnoc_pcie_sf_axi_clk>
 *   perst-gpio = <tlmm 94>; wake-gpio = <tlmm 96>; clkreq-gpio = <tlmm 95>
 *
 * The GCC registers come from Linux's drivers/clk/qcom/gcc-sm8650.c:
 *   gdsc  pcie_0_gdsc      gdscr 0x6b004, collapse vote 0x5214c bit 0
 *   gdsc  pcie_0_phy_gdsc  gdscr 0x6c000, collapse vote 0x5214c bit 3
 *   clk   gcc_pcie_0_slv_axi_clk    enable 0x52008 bit 0, halt 0x6b020
 *   clk   gcc_pcie_0_mstr_axi_clk   enable 0x52008 bit 1, halt 0x6b02c
 *   clk   gcc_pcie_0_cfg_ahb_clk    enable 0x52008 bit 2, halt 0x6b038
 *   clk   gcc_pcie_0_aux_clk        enable 0x52008 bit 3, halt 0x6b03c
 *   clk   gcc_pcie_0_pipe_clk       enable 0x52008 bit 4, halt 0x6b048
 *   clk   gcc_pcie_0_slv_q2a_axi_clk enable 0x52008 bit 5, halt 0x6b01c
 *   clk   gcc_pcie_0_phy_rchng_clk  enable 0x52000 bit 22, halt 0x6b054
 *   reset GCC_PCIE_0_BCR 0x6b000, GCC_PCIE_0_PHY_BCR 0x6c01c,
 *         GCC_PCIE_0_NOCSR_COM_PHY_BCR 0x6c020, GCC_PCIE_PHY_BCR 0x6f000,
 *         GCC_PCIE_PHY_CFG_AHB_BCR 0x6f00c, GCC_PCIE_PHY_COM_BCR 0x6f010
 */
#ifndef GIULIA_PCIE_H
#define GIULIA_PCIE_H

/* dt: the gcc node is clock-controller@100000, 0xc0000 long (the GPU driver maps the same:
 * ml_io_map(0x100000, 0xc0000)); 0x71004 is an offset inside it, not its address. */
#define PCIE_GCC_PHYS           0x100000UL
#define PCIE_GCC_SIZE           0xc0000UL
#define PCIE_PARF_PHYS          0x1c00000UL
#define PCIE_PARF_SIZE          0x3000UL
#define PCIE_PHY_PHYS           0x1c06000UL
#define PCIE_PHY_SIZE           0x2000UL
/* Where the findings are left for the loader to read: the battery's shared page, its last quarter
 * of a kilobyte (the structure the battery driver uses is at its start). */
#define PCIE_SHARED_PA          0xb8013000UL
#define PCIE_SHARED_OFFSET      0xf00
#define PCIE_SHARED_MAGIC       0x45434950u      /* "PICE", little endian */

#define PCIE_DBI_PHYS           0x60000000UL
#define PCIE_DBI_SIZE           0x1000UL

/* GCC registers (gcc-sm8650.c) */
#define GCC_GDSC_COLLAPSE       0x5214c
/* gcc-pineapple.c, per-clock enable_reg/enable_mask:
 *   0x52008: cfg_ahb 2, mstr_axi 1, slv_axi 0, slv_q2a_axi 5, aux 3, cnoc_pcie_sf_axi 6
 *   0x52000: phy_rchng 22, aggre_noc_pcie_axi 12, ddrss_pcie_sf_qtb 19,
 *            cfg_noc_pcie_anoc_ahb 20
 * The port only ever set bits 0-6 and bit 22, so the AXI/ANOC path clocks were never on. */
#define PCIE_CLK_VOTE1_BITS     0x7fu           /* 0x52008: the six branch clocks */
/* bit 22 is phy_rchng, bit 12 is aggre_noc_pcie_axi. Bits 19 (ddrss_pcie_sf_qtb) and 20
 * (cfg_noc_pcie_anoc_ahb) are left off for now: their source RCGs are chosen by ClockDxe, and
 * gating the branch on without them stops the boot before the findings are written. */
#define PCIE_CLK_VOTE0_BITS     ((1u << 22) | (1u << 12))
#define GCC_CLK_CBCR0           0x52000         /* the bank that holds phy_rchng (bit 22) */
#define GCC_CLK_CBCR1           0x52008         /* the bank that holds the PCIe branch clocks */
#define GCC_PCIE_GDSCR          0x6b004
#define GCC_PCIE_PHY_GDSCR      0x6c000
#define GCC_PCIE_0_BCR          0x6b000
#define GCC_PCIE_0_PHY_BCR      0x6c01c
#define GCC_PCIE_0_NOCSR_BCR    0x6c020
#define GCC_PCIE_PHY_BCR        0x6f000
#define GCC_PCIE_PHY_CFG_BCR    0x6f00c
#define GCC_PCIE_PHY_COM_BCR    0x6f010
/* gcc-pineapple.c: gcc_pcie_0_pipe_clk_src mux at 0x6b070 (0 = the PHY's pipe clock, 2 = TCXO)
 * and gcc_pcie_0_aux_clk_src's RCG at 0x6b074 (parent 0 = TCXO, update bit at +4). */
/* phy-qcom-qmp-pcie.c: the PHY is only running after its PCS reset is released and the SerDes and
 * the PCS are started - the port wrote the register tables but never did either. */
#define PCIE_PHY_SW_RESET       0x000           /* bit 0: SW_RESET */
#define PCIE_PHY_START_CTRL     0x008           /* bit 0 SerDes start, bit 1 PCS start */
#define PCIE_PHY_PCS_STATUS     0x174           /* bit 6: PHYSTATUS (0 = ready) */
#define PCIE_PHY_STATUS_214     0x214           /* the reference's readiness word: bit 6 = 0 */
#define PCIE_PARF_SID_CTRL      0x2c00
#define PCIE_PARF_SID_TABLE     0x2000
#define PCIE_PARF_CFG_BITS_3REG 0x2c4
#define PCIE_DBI_LANE_SKEW      0x714
/* tcsr_pcie_0_clkref_en: the reference clock the PHY and the endpoint both need. UniXNU's clock
 * list has it and its link layer checks REFCLK 0x1ff1100 bit 0 == 1 before training; the port
 * never enabled it. */
#define PCIE_TCSR_CLKREF_PHYS   0x1ff1000UL
#define PCIE_TCSR_CLKREF_EN     0x100
/* gcc_pcie_0_phy_rchng_clk_src: config at 0x6b05c (bit 20 = "use 19.2 MHz), update by setting
 * bit 0 of 0x6b058 and waiting for it to clear (WifiPciePolicy.h, gw_rchng_update). */
#define GCC_PCIE_0_RCHNG_RCG    0x6b05c
#define GCC_PCIE_0_RCHNG_CMD    0x6b058
#define GCC_PCIE_0_PIPE_MUX     0x6b070
#define GCC_PCIE_0_AUX_RCG      0x6b074
#define GCC_PCIE_0_AUX_CMD      0x6b078
#define GCC_PCIE_SLV_AXI_HALT   0x6b020
#define GCC_PCIE_MSTR_AXI_HALT  0x6b02c
#define GCC_PCIE_CFG_AHB_HALT   0x6b038
#define GCC_PCIE_AUX_HALT       0x6b03c
#define GCC_PCIE_PIPE_HALT      0x6b048
#define GCC_PCIE_RCHNG_HALT     0x6b054

/* PARF registers (Linux pcie-qcom.c) */
#define PARF_SYS_CTRL           0x000
#define PARF_INT_ALL_STATUS     0x224
#define PARF_INT_ALL_CLEAR      0x228

static vm_offset_t pcie_gcc, pcie_parf, pcie_phy;

struct pcie_findings {
	uint32_t magic;
	uint32_t ok;                    /* 1: the controller answered */
	uint32_t gdscr;                 /* gcc pcie_0_gdsc after the vote */
	uint32_t phy_gdscr;             /* gcc pcie_0_phy_gdsc after the vote */
	uint32_t collapse;
	uint32_t cbcr0, cbcr1;
	uint32_t ra[6];                 /* the six reset registers after the deassert */
	uint32_t parf_sys_ctrl;
	uint32_t parf_int_status;
	uint32_t parf_words[4];         /* four more PARF words: the whole first 16 bytes */
	uint32_t pad[2];
};

extern int redwood_pcie_marker;

static struct pcie_findings pcie_last;
static volatile int pcie_last_valid;

/* init-time printf never reaches the log the loader can read (the ring is not up yet), but a
 * thread's does - the battery driver's own lines show up - so the last findings are printed again
 * from one, a few seconds into the boot. */
static void
pcie_report_thread(void *arg, wait_result_t wres)
{
	for (int i = 0; i < 20; i++) {
		printf("pcie: rep%d ok=%u gdscr=%#x phy=%#x cbcr0=%#x cbcr1=%#x ra0=%#x ra1=%#x ra2=%#x\n",
		    i, pcie_last.ok, pcie_last.gdscr, pcie_last.phy_gdscr, pcie_last.cbcr0,
		    pcie_last.cbcr1, pcie_last.ra[0], pcie_last.ra[1], pcie_last.ra[2]);
		delay_for_interval(3, NSEC_PER_SEC);
	}
	delay_for_interval(3600, NSEC_PER_SEC);
}

static void
pcie_report_start(void)
{
	static int started;
	thread_t thread;

	if (started || !pcie_last_valid) {
		return;
	}
	started = 1;
	if (kernel_thread_start(pcie_report_thread, NULL, &thread) == KERN_SUCCESS) {
		thread_deallocate(thread);
	}
}

static volatile uint32_t pcie_cesta_status, pcie_cesta_geometry, pcie_cesta_perf;

static bool a750_pcie_cesta_take(void);

static vm_offset_t pcie_shared_page(void);

static void
pcie_leave_findings(struct pcie_findings *f)
{
	vm_offset_t page = pcie_shared_page();
	struct pcie_findings *where;

	f->magic = PCIE_SHARED_MAGIC;
	redwood_pcie_marker = (int)f->ok;       /* printed by the battery thread */
	pcie_last = *f;
	pcie_last_valid = 1;
	pcie_report_start();
	if (page == 0) {
		return;
	}
	where = (struct pcie_findings *)(page + PCIE_SHARED_OFFSET);
	*where = *f;
}
static int pcie_step_done;

static uint32_t pcie_rd(vm_offset_t base, uint32_t off)
{
	return *(volatile uint32_t *)(base + off);
}

static void pcie_wr(vm_offset_t base, uint32_t off, uint32_t value)
{
	*(volatile uint32_t *)(base + off) = value;
}


/*
 * A votable GDSC is only really on when its collapse vote is set AND its SW_COLLAPSE bit is
 * cleared; the vote alone leaves it collapsed (the first attempts read back 0x22f801: bit 0 set,
 * PWR_ON clear, and the PHY answered nothing).
 */
static bool
pcie_power_domain_on(uint32_t gdscr_offset)
{
	uint32_t value = pcie_rd(pcie_gcc, gdscr_offset);

	value &= ~1u;                   /* SW_COLLAPSE: 0 asks for power */
	pcie_wr(pcie_gcc, gdscr_offset, value);
	for (unsigned wait = 0; wait < 50; wait++) {
		value = pcie_rd(pcie_gcc, gdscr_offset);
		if (value & (1u << 31)) {       /* PWR_ON */
			return true;
		}
		delay_for_interval(1, NSEC_PER_MSEC);
	}
	return false;
}

static bool pcie_map(void)
{
	if (pcie_gcc != 0) {
		return true;
	}
	pcie_gcc = ml_io_map_unmappable(PCIE_GCC_PHYS, PCIE_GCC_SIZE, VM_WIMG_WCOMB);
	pcie_parf = ml_io_map_unmappable(PCIE_PARF_PHYS, PCIE_PARF_SIZE, VM_WIMG_WCOMB);
	pcie_phy = ml_io_map_unmappable(PCIE_PHY_PHYS, PCIE_PHY_SIZE, VM_WIMG_WCOMB);
	if (pcie_gcc == 0 || pcie_parf == 0 || pcie_phy == 0) {
		printf("pcie: the registers cannot be mapped (gcc %#lx, parf %#lx, phy %#lx)\n",
		    (unsigned long)pcie_gcc, (unsigned long)pcie_parf, (unsigned long)pcie_phy);
		return false;
	}
	return true;
}

/*
 * Step 1: the controller's power, clocks and resets. Nothing is written to the controller itself
 * yet; what it answers to a read at the end says whether it is alive (the read that reset the
 * phone on 10 November was made with all of this off).
 */
static bool a750_pcie_step1(void)
{
	uint32_t v;

	if (!pcie_map()) {
		struct pcie_findings g = { 0 };

		g.ok = 398;                     /* the controller window could not be mapped */
		pcie_leave_findings(&g);
		return false;
	}
	printf("pcie: 1: gcc %#lx, parf %#lx, phy %#lx\n", (unsigned long)pcie_gcc, (unsigned long)pcie_parf,
	    (unsigned long)pcie_phy);

	/* What the bootloader left: read before anything is written. */
	printf("pcie: 1: before: gdscr %#x/%#x collapse %#x cbcr0 %#x cbcr1 %#x\n",
	    pcie_rd(pcie_gcc, GCC_PCIE_GDSCR), pcie_rd(pcie_gcc, GCC_PCIE_PHY_GDSCR),
	    pcie_rd(pcie_gcc, GCC_GDSC_COLLAPSE), pcie_rd(pcie_gcc, GCC_CLK_CBCR0),
	    pcie_rd(pcie_gcc, GCC_CLK_CBCR1));

	/* The two power domains: their collapse vote is what keeps them on, and SW_COLLAPSE cleared
	 * is what turns them on. */
	v = pcie_rd(pcie_gcc, GCC_GDSC_COLLAPSE);
	/* the reference implementation on the same chip family CLEARS these bits - a set bit keeps the
	 * domain collapsed, which is why the port's reading was 0x22f801 (bit 0 set, PWR_ON clear) */
	pcie_wr(pcie_gcc, GCC_GDSC_COLLAPSE, v & ~((1u << 0) | (1u << 3)));
	delay_for_interval(1, NSEC_PER_MSEC);
	printf("pcie: 1: collapse vote %#x -> %#x; gdscr %#x/%#x\n", v, pcie_rd(pcie_gcc, GCC_GDSC_COLLAPSE),
	    pcie_rd(pcie_gcc, GCC_PCIE_GDSCR), pcie_rd(pcie_gcc, GCC_PCIE_PHY_GDSCR));
	printf("pcie: 1: core domain %s; phy domain %s\n",
	    pcie_power_domain_on(GCC_PCIE_GDSCR) ? "is on" : "did not come on",
	    pcie_power_domain_on(GCC_PCIE_PHY_GDSCR) ? "is on" : "did not come on");
	printf("pcie: 1: gdscr now %#x/%#x\n", pcie_rd(pcie_gcc, GCC_PCIE_GDSCR),
	    pcie_rd(pcie_gcc, GCC_PCIE_PHY_GDSCR));

	/* The branch clocks: slv_axi, mstr_axi, cfg_ahb, aux, pipe, slv_q2a (bits 0-5) and
	 * gcc_cnoc_pcie_sf_axi_clk (bit 6, the AHB path to the controller: without it every read of
	 * the PARF and PHY windows came back zero), and phy_rchng. */
	v = pcie_rd(pcie_gcc, GCC_CLK_CBCR1);
	pcie_wr(pcie_gcc, GCC_CLK_CBCR1, v | 0x7fu);
	v = pcie_rd(pcie_gcc, GCC_CLK_CBCR0);
	pcie_wr(pcie_gcc, GCC_CLK_CBCR0, v | PCIE_CLK_VOTE0_BITS);
	delay_for_interval(1, NSEC_PER_MSEC);
	printf("pcie: 1: clock enable: cbcr0 %#x cbcr1 %#x\n", pcie_rd(pcie_gcc, GCC_CLK_CBCR0),
	    pcie_rd(pcie_gcc, GCC_CLK_CBCR1));
	printf("pcie: 1: clock halts: slv %#x mstr %#x ahb %#x aux %#x pipe %#x rchng %#x\n",
	    pcie_rd(pcie_gcc, GCC_PCIE_SLV_AXI_HALT), pcie_rd(pcie_gcc, GCC_PCIE_MSTR_AXI_HALT),
	    pcie_rd(pcie_gcc, GCC_PCIE_CFG_AHB_HALT), pcie_rd(pcie_gcc, GCC_PCIE_AUX_HALT),
	    pcie_rd(pcie_gcc, GCC_PCIE_PIPE_HALT), pcie_rd(pcie_gcc, GCC_PCIE_RCHNG_HALT));

	/* The resets: bit 0 asserts, so it is cleared. */
	printf("pcie: 1: reset before: %#x %#x %#x %#x %#x %#x\n", pcie_rd(pcie_gcc, GCC_PCIE_0_BCR),
	    pcie_rd(pcie_gcc, GCC_PCIE_0_PHY_BCR), pcie_rd(pcie_gcc, GCC_PCIE_0_NOCSR_BCR),
	    pcie_rd(pcie_gcc, GCC_PCIE_PHY_BCR), pcie_rd(pcie_gcc, GCC_PCIE_PHY_CFG_BCR),
	    pcie_rd(pcie_gcc, GCC_PCIE_PHY_COM_BCR));
	pcie_wr(pcie_gcc, GCC_PCIE_0_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_0_PHY_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_0_NOCSR_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_PHY_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_PHY_CFG_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_PHY_COM_BCR, 0);
	delay_for_interval(1, NSEC_PER_MSEC);
	printf("pcie: 1: reset after: %#x %#x %#x %#x %#x %#x\n", pcie_rd(pcie_gcc, GCC_PCIE_0_BCR),
	    pcie_rd(pcie_gcc, GCC_PCIE_0_PHY_BCR), pcie_rd(pcie_gcc, GCC_PCIE_0_NOCSR_BCR),
	    pcie_rd(pcie_gcc, GCC_PCIE_PHY_BCR), pcie_rd(pcie_gcc, GCC_PCIE_PHY_CFG_BCR),
	    pcie_rd(pcie_gcc, GCC_PCIE_PHY_COM_BCR));

	/* The controller itself: two reads that, with all of the above off, reset the phone. */
	{
		struct pcie_findings f = { 0 };

		f.gdscr = pcie_rd(pcie_gcc, GCC_PCIE_GDSCR);
		f.phy_gdscr = pcie_rd(pcie_gcc, GCC_PCIE_PHY_GDSCR);
		f.collapse = pcie_rd(pcie_gcc, GCC_GDSC_COLLAPSE);
		f.cbcr0 = pcie_rd(pcie_gcc, GCC_CLK_CBCR0);
		f.cbcr1 = pcie_rd(pcie_gcc, GCC_CLK_CBCR1);
		f.ra[0] = pcie_rd(pcie_gcc, GCC_PCIE_0_BCR);
		f.ra[1] = pcie_rd(pcie_gcc, GCC_PCIE_0_PHY_BCR);
		f.ra[2] = pcie_rd(pcie_gcc, GCC_PCIE_0_NOCSR_BCR);
		f.ra[3] = pcie_rd(pcie_gcc, GCC_PCIE_PHY_BCR);
		f.ra[4] = pcie_rd(pcie_gcc, GCC_PCIE_PHY_CFG_BCR);
		f.ra[5] = pcie_rd(pcie_gcc, GCC_PCIE_PHY_COM_BCR);
		for (unsigned i = 0; i < 4; i++) {
			f.parf_words[i] = pcie_rd(pcie_parf, 4 * i);
		}
		f.parf_sys_ctrl = pcie_rd(pcie_parf, PARF_SYS_CTRL);
		f.parf_int_status = pcie_rd(pcie_parf, PARF_INT_ALL_STATUS);
		f.ok = 1;
		pcie_leave_findings(&f);
		printf("pcie: 1: parf sys ctrl %#x; int status %#x\n", f.parf_sys_ctrl, f.parf_int_status);
		printf("pcie: 1: THE PCIE CONTROLLER ANSWERS; its registers are readable\n");
	}
	pcie_step_done = 1;
	return true;
}


struct pcie_phy_triplet {
	uint16_t offset;
	uint8_t value;
	uint8_t delay_us;
};

/* The PHY sequence the device tree gives (dt: qcom,phy-sequence of pcie@1c00000):
 * triplets of offset, value, and microseconds to wait afterwards. The vendor driver writes
 * them in order into the PHY window and then waits for the status bit. */
static const struct pcie_phy_triplet pcie_phy_sequence[] = {
	{ 0x240, 0x03, 0 },
	{ 0x0c0, 0x01, 0 },
	{ 0x0cc, 0x62, 0 },
	{ 0x0d0, 0x02, 0 },
	{ 0x060, 0xf8, 0 },
	{ 0x064, 0x01, 0 },
	{ 0x000, 0x93, 0 },
	{ 0x004, 0x01, 0 },
	{ 0x0e0, 0x90, 0 },
	{ 0x0e4, 0x82, 0 },
	{ 0x0f4, 0x07, 0 },
	{ 0x070, 0x02, 0 },
	{ 0x010, 0x02, 0 },
	{ 0x074, 0x16, 0 },
	{ 0x014, 0x16, 0 },
	{ 0x078, 0x36, 0 },
	{ 0x018, 0x36, 0 },
	{ 0x110, 0x08, 0 },
	{ 0x0bc, 0x0a, 0 },
	{ 0x120, 0x42, 0 },
	{ 0x080, 0x04, 0 },
	{ 0x084, 0x0d, 0 },
	{ 0x020, 0x0a, 0 },
	{ 0x024, 0x1a, 0 },
	{ 0x088, 0x41, 0 },
	{ 0x028, 0x34, 0 },
	{ 0x090, 0xab, 0 },
	{ 0x094, 0xaa, 0 },
	{ 0x098, 0x01, 0 },
	{ 0x030, 0x55, 0 },
	{ 0x034, 0x55, 0 },
	{ 0x038, 0x01, 0 },
	{ 0x140, 0x14, 0 },
	{ 0x164, 0x34, 0 },
	{ 0x03c, 0x01, 0 },
	{ 0x01c, 0x04, 0 },
	{ 0x174, 0x16, 0 },
	{ 0x1bc, 0x0f, 0 },
	{ 0x170, 0xa0, 0 },
	{ 0x11a4, 0x38, 0 },
	{ 0x10dc, 0x11, 0 },
	{ 0x1160, 0xbf, 0 },
	{ 0x1164, 0xbf, 0 },
	{ 0x1168, 0xb7, 0 },
	{ 0x116c, 0xea, 0 },
	{ 0x115c, 0x3f, 0 },
	{ 0x1174, 0x5c, 0 },
	{ 0x1178, 0x9c, 0 },
	{ 0x117c, 0x1a, 0 },
	{ 0x1180, 0x89, 0 },
	{ 0x1170, 0xdc, 0 },
	{ 0x1188, 0x94, 0 },
	{ 0x118c, 0x5b, 0 },
	{ 0x1190, 0x1a, 0 },
	{ 0x1194, 0x89, 0 },
	{ 0x10cc, 0x00, 0 },
	{ 0x1008, 0x09, 0 },
	{ 0x1014, 0x05, 0 },
	{ 0x104c, 0x08, 0 },
	{ 0x1050, 0x08, 0 },
	{ 0x10d8, 0x0f, 0 },
	{ 0x1118, 0x1c, 0 },
	{ 0x10f8, 0x07, 0 },
	{ 0x11f8, 0x08, 0 },
	{ 0x1600, 0x00, 0 },
	{ 0xe84, 0x15, 0 },
	{ 0xe90, 0x3f, 0 },
	{ 0xee4, 0x02, 0 },
	{ 0xe40, 0x09, 0 },
	{ 0xe3c, 0x15, 0 },
	{ 0x19a4, 0x38, 0 },
	{ 0x18dc, 0x11, 0 },
	{ 0x1960, 0xbf, 0 },
	{ 0x1964, 0xbf, 0 },
	{ 0x1968, 0xb7, 0 },
	{ 0x196c, 0xea, 0 },
	{ 0x195c, 0x3f, 0 },
	{ 0x1974, 0x5c, 0 },
	{ 0x1978, 0x9c, 0 },
	{ 0x197c, 0x1a, 0 },
	{ 0x1980, 0x89, 0 },
	{ 0x1970, 0xdc, 0 },
	{ 0x1988, 0x94, 0 },
	{ 0x198c, 0x5b, 0 },
	{ 0x1990, 0x1a, 0 },
	{ 0x1994, 0x89, 0 },
	{ 0x18cc, 0x00, 0 },
	{ 0x1808, 0x09, 0 },
	{ 0x1814, 0x05, 0 },
	{ 0x184c, 0x08, 0 },
	{ 0x1850, 0x08, 0 },
	{ 0x18d8, 0x0f, 0 },
	{ 0x1918, 0x1c, 0 },
	{ 0x18f8, 0x07, 0 },
	{ 0x19f8, 0x08, 0 },
	{ 0x1684, 0x15, 0 },
	{ 0x1690, 0x3f, 0 },
	{ 0x16e4, 0x02, 0 },
	{ 0x1640, 0x09, 0 },
	{ 0x163c, 0x15, 0 },
	{ 0x2dc, 0x05, 0 },
	{ 0x388, 0x77, 0 },
	{ 0x398, 0x0b, 0 },
	{ 0x6a4, 0x1e, 0 },
	{ 0x6f4, 0x27, 0 },
	{ 0x3e0, 0x0f, 0 },
	{ 0x60c, 0x1d, 0 },
	{ 0x614, 0x07, 0 },
	{ 0x620, 0xc1, 0 },
	{ 0x694, 0x00, 0 },
	{ 0x3d0, 0x8c, 0 },
	{ 0x368, 0x17, 0 },
	{ 0x370, 0x2e, 0 },
	{ 0x200, 0x00, 0 },
	{ 0x244, 0x03, 0 },
};

#define PCIE_PHY_STATUS_OFFSET  0x214
#define PCIE_PHY_STATUS_BIT     6
#define PCIE_PHY_POWER_DOWN     0x240

/*
 * Step 2: the PHY. The device tree carries its whole sequence (qcom,phy-sequence, 115 triplets of
 * offset, value and microseconds), which is what the vendor driver writes; nothing is guessed.
 * Afterwards its status register says whether the PLL locked (bit 6 of 0x214).
 */
static bool a750_pcie_step2(void)
{
	struct pcie_findings f = { 0 };
	uint32_t status = 0;
	bool locked = false;

	if (!pcie_map()) {
		return false;
	}
	printf("pcie: 2: writing %u PHY triplets\n", (unsigned)(sizeof(pcie_phy_sequence) / sizeof(pcie_phy_sequence[0])));
	for (unsigned i = 0; i < sizeof(pcie_phy_sequence) / sizeof(pcie_phy_sequence[0]); i++) {
		const struct pcie_phy_triplet *t = &pcie_phy_sequence[i];

		pcie_wr(pcie_phy, t->offset, t->value);
		if (t->delay_us != 0) {
			delay_for_interval(t->delay_us, NSEC_PER_USEC);
		}
	}
	for (unsigned wait = 0; wait < 200; wait++) {
		status = pcie_rd(pcie_phy, PCIE_PHY_STATUS_OFFSET);
		if (status & (1u << PCIE_PHY_STATUS_BIT)) {
			locked = true;
			break;
		}
		delay_for_interval(1, NSEC_PER_MSEC);
	}
	f.ok = locked ? 2 : 1;
	f.gdscr = status;
	f.phy_gdscr = pcie_rd(pcie_phy, PCIE_PHY_POWER_DOWN);
	f.collapse = pcie_rd(pcie_gcc, GCC_GDSC_COLLAPSE);
	f.parf_words[0] = pcie_rd(pcie_parf, PARF_SYS_CTRL);
	f.parf_words[1] = pcie_rd(pcie_parf, PARF_INT_ALL_STATUS);
	pcie_leave_findings(&f);
	printf("pcie: 2: PHY status %#x: %s\n", status, locked ? "the PLL locked" : "NOT locked");
	return locked;
}



/* cmd-db, the boot loader's table of RPMh resources: the same layout redwood_adsp.c uses (it is
 * mapped at aop_cmd_db_region@81c60000, and its magic is db 30 03 0c). */
#define PCIE_CMD_DB_PHYS        0x81c60000UL
#define PCIE_CMD_DB_SIZE        0x20000UL

struct pcie_cmd_db_slave {
	uint16_t id, header_offset, data_offset, count, version, reserved[3];
};

struct pcie_cmd_db_header {
	uint32_t version;
	uint8_t magic[4];
	struct pcie_cmd_db_slave slave[8];
	uint32_t checksum, reserved;
	uint8_t data[];
};

struct pcie_cmd_db_entry {
	char id[8];
	uint32_t priority[2];
	uint32_t address;
	uint16_t length, offset;
};

static const struct pcie_cmd_db_header *pcie_cmd_db;

/* What the database says about one resource: its address and the levels it lists. */
struct pcie_rail {
	char name[8];
	uint32_t address;
	uint16_t levels[8];
	uint16_t count;
};

static vm_offset_t pcie_shared_page(void)
{
	/* the loader passes this page's address on the command line, and it moves between builds
	 * (this boot: 0xb8012000; the port had 0xb8013000 written down, so nothing was ever found) */
	static uint64_t pa;

	if (pa == 0) {
		uint64_t got = 0;

		if (PE_parse_boot_argn("battery_shared_pa", &got, sizeof(got)) && got != 0) {
			pa = got;
		} else {
			pa = PCIE_SHARED_PA;
		}
	}
	return ml_io_map_unmappable((vm_offset_t)(pa & ~0xfffull), 0x1000, VM_WIMG_WCOMB);
}

static bool pcie_look_up(const char *name, struct pcie_rail *rail)
{
	char id[8] = { 0 };

	if (pcie_cmd_db == NULL) {
		pcie_cmd_db = (const struct pcie_cmd_db_header *)ml_io_map_unmappable(PCIE_CMD_DB_PHYS, PCIE_CMD_DB_SIZE,
		    VM_WIMG_WCOMB);
	}
	if (pcie_cmd_db == NULL || pcie_cmd_db->magic[0] != 0xdb || pcie_cmd_db->magic[1] != 0x30 ||
	    pcie_cmd_db->magic[2] != 0x03 || pcie_cmd_db->magic[3] != 0x0c) {
		return false;
	}
	strlcpy(rail->name, name, sizeof(rail->name));
	strlcpy(id, name, sizeof(id));
	for (unsigned s = 0; s < 8; s++) {
		const struct pcie_cmd_db_slave *slave = &pcie_cmd_db->slave[s];

		if (slave->id == 0 || slave->count > 512) {
			continue;
		}
		const struct pcie_cmd_db_entry *entry = (const struct pcie_cmd_db_entry *)
		    (pcie_cmd_db->data + slave->header_offset);

		for (unsigned i = 0; i < slave->count; i++) {
			if (memcmp(entry[i].id, id, sizeof(id)) != 0) {
				continue;
			}
			if ((unsigned)slave->data_offset + entry[i].offset + entry[i].length > PCIE_CMD_DB_SIZE - 0x1000) {
				return false;
			}
			const uint8_t *data = pcie_cmd_db->data + slave->data_offset + entry[i].offset;

			rail->address = entry[i].address;
			rail->count = 0;
			for (unsigned l = 0; l < entry[i].length / 2u && l < 8; l++) {
				uint16_t value = (uint16_t)(data[2 * l] | data[2 * l + 1] << 8);

				if (value == 0) {
					break;
				}
				rail->levels[rail->count++] = value;
			}
			return true;
		}
	}
	return false;
}

/*
 * Step 3: what RPMh offers for the PCIe PHY's rails. The device tree names them
 *   vreg-qref pm_v8_l1, vreg-1p2 pm_v8_l3, vreg-0p9 pm_v6e_l3, vreg-cx pm_v8_s8_level
 * and the database knows them by the resource names below; this step only reads.
 */
static const char *pcie_rail_names[] = {
	"ldoi1", "ldoi3", "ldoe3", "smps8", "ldob1", "ldob3", "smps3", "ldoa1",
};

static bool a750_pcie_step3(void)
{
	struct pcie_rail rails[8] = { 0 };
	vm_offset_t page = pcie_shared_page();
	unsigned found = 0;

	if (page == 0) {
		return false;
	}
	for (unsigned i = 0; i < sizeof(pcie_rail_names) / sizeof(pcie_rail_names[0]); i++) {
		if (pcie_look_up(pcie_rail_names[i], &rails[found])) {
			found++;
		}
	}
	memcpy((void *)page, &found, sizeof(found));
	memcpy((void *)(page + 4), rails, sizeof(struct pcie_rail) * found);
	printf("pcie: 3: %u of %u rails found in the command database\n", found,
	    (unsigned)(sizeof(pcie_rail_names) / sizeof(pcie_rail_names[0])));
	return true;
}


/* The sequencer the requests go through: the apps RSC's drv-2 (the same block redwood_adsp.c
 * uses; 0x17a00000 is not ours to read and resets the phone). */
#define PCIE_RSC_PHYS           0x17a20000UL
#define PCIE_RSC_SIZE           0x10000UL
/* RSC v3 (redwood_adsp.c reads the version; this phone says 3.0): the registers inside a TCS */
#define PCIE_TCS_BASE           0xd00
/* Which TCS carries an active request, from the device tree's qcom,tcs-config of this RSC
 * (drv-2): <WAKE 3> <ACTIVE 2> <SLEEP 2> <CONTROL 0>. Linux hands them out in that order, so
 * WAKE has 0-2, ACTIVE 3-4 and SLEEP 5-6; the port had been writing TCS 0, a wake TCS, which is
 * why the request was taken and no completion ever came. */
#define PCIE_ACTIVE_TCS         3
#define PCIE_ACTIVE_TCS_MASK    0x18u
#define PCIE_TCS(n)             (PCIE_TCS_BASE + 672 * (n))
#define PCIE_TCS_CONTROL        0x24
#define PCIE_TCS_STATUS         0x28
#define PCIE_TCS_ENABLED        0x2c
#define PCIE_TCS_COMMAND(n)     (0x34 + 24 * (n))
#define PCIE_TCS_WAIT_FOR_DONE  0x20
#define PCIE_TCS_ACTIVE_MODE    (1u << 16)
#define PCIE_TCS_TRIGGER        (1u << 24)
#define PCIE_RSC_IRQ_STATUS     (PCIE_TCS_BASE + 0x04)
#define PCIE_RSC_IRQ_CLEAR      (PCIE_TCS_BASE + 0x08)
#define PCIE_MSGID_WRITE_WAITED (8u | 1u << 8 | 1u << 16)

/* RPMh's VRM registers (from Linux's qcom-rpmh-regulator.c): voltage in millivolts in the low 13
 * bits, then enable in bit 0 of the next word, then the mode in bits 2:0. */
#define PCIE_VREG_VOLTAGE       0x0
#define PCIE_VREG_ENABLE        0x4
#define PCIE_VREG_MODE          0x8
#define PCIE_PMIC5_LDO_HPM      7

struct pcie_reg_request {
	const char *name;
	uint32_t voltage_mv;
};

/* What the device tree says these rails give: vreg-1p2 exactly 1.2 V, vreg-qref 0.88-0.912 V,
 * vreg-0p9 0.88-0.92 V. */
static const struct pcie_reg_request pcie_regs[] = {
	{ "ldoi3", 1200 },      /* vreg-1p2 */
	{ "ldoi1", 880 },       /* vreg-qref */
	{ "ldoe3", 900 },       /* vreg-0p9 */
};

static vm_offset_t pcie_rsc;

/* What the RPMh write saw, for the loader to read (shared page, offset 0x200). */
struct pcie_rpmh_diag {
	uint32_t magic;
	uint32_t rsc;                   /* its mapped address: 0 means it could not be mapped */
	uint32_t tcs_status;
	uint32_t tcs_control;
	uint32_t irq_status_before;
	uint32_t irq_status_after;
	uint32_t commands;
	uint32_t answered;
	uint32_t control_after_clear;
	uint32_t status_after_clear;
};

#define PCIE_DIAG_MAGIC 0x47444950u    /* "PIDG" */
#define PCIE_DIAG_OFFSET 0x200

static void
pcie_leave_diag(struct pcie_rpmh_diag *d)
{
	vm_offset_t page = pcie_shared_page();

	if (page != 0) {
		d->magic = PCIE_DIAG_MAGIC;
		memcpy((void *)(page + PCIE_DIAG_OFFSET), d, sizeof(*d));
	}
}

static bool
pcie_rsc_ready(void)
{
	if (pcie_rsc != 0) {
		return true;
	}
	pcie_rsc = ml_io_map_unmappable(PCIE_RSC_PHYS, PCIE_RSC_SIZE, VM_WIMG_WCOMB);
	if (pcie_rsc == 0) {
		return false;
	}
	/* Linux's rpmh_rsc_probe(): "let the active TCSes interrupt". Without this the sequencer
	 * takes the commands and never says done (the first attempt at this: nine commands written,
	 * status free, and no interrupt at all). */
	pcie_wr(pcie_rsc, PCIE_TCS_BASE, PCIE_ACTIVE_TCS_MASK);
	return true;
}

/* Ask RPMh, through TCS 0, for these writes: one command per register write. */
static bool
pcie_rpmh_write_tcs(unsigned tcs, const uint32_t *addresses, const uint32_t *values, unsigned count)
{
	uint32_t done = 0, control;
	unsigned enable = 0;

	struct pcie_rpmh_diag d = { 0 };

	d.commands = count;
	if (!pcie_rsc_ready() || count == 0 || count > 16) {
		d.answered = 0;
		pcie_leave_diag(&d);
		printf("pcie: 4: the sequencer is not there (rsc %#lx) or the command count is %u\n",
		    (unsigned long)pcie_rsc, count);
		return false;
	}
	d.rsc = (uint32_t)pcie_rsc;
	d.tcs_status = pcie_rd(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_STATUS);
	d.tcs_control = pcie_rd(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_CONTROL);
	d.irq_status_before = pcie_rd(pcie_rsc, PCIE_RSC_IRQ_STATUS);
	/* The status register is not a busy flag: Linux keeps its own bitmap and never reads it
	 * (rpmh-rsc.c). Treating zero as "busy" meant the request was only ever sent when the
	 * register happened to read one, which is why some runs got an answer and most did not.
	 * So: clear the trigger, let it settle, and go. */
	{
		uint32_t control = pcie_rd(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_CONTROL) & ~PCIE_TCS_TRIGGER;

		pcie_wr(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_CONTROL, control);
		delay_for_interval(1, NSEC_PER_MSEC);
		d.control_after_clear = pcie_rd(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_CONTROL);
		d.status_after_clear = pcie_rd(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_STATUS);
		printf("pcie: after clear: control %#x (trigger %s), status %#x\n", d.control_after_clear,
		    (d.control_after_clear & PCIE_TCS_TRIGGER) ? "STILL SET" : "cleared", d.status_after_clear);
	}
	pcie_wr(pcie_rsc, PCIE_RSC_IRQ_CLEAR, 1u << tcs);
	/* Linux's tcs_invalidate(): the TCS must not still have commands enabled from a previous
	 * request. */
	pcie_wr(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_ENABLED, 0);
	for (unsigned wait = 0; wait < 100; wait++) {
		if (pcie_rd(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_ENABLED) == 0) {
			break;
		}
		delay_for_interval(1, NSEC_PER_MSEC);
	}
	for (unsigned i = 0; i < count; i++) {
		pcie_wr(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_COMMAND(i), PCIE_MSGID_WRITE_WAITED);
		pcie_wr(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_COMMAND(i) + 4, addresses[i]);
		pcie_wr(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_COMMAND(i) + 8, values[i]);
		enable |= 1u << i;
	}
	pcie_wr(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_WAIT_FOR_DONE, enable);
	pcie_wr(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_ENABLED, enable);
	delay_for_interval(1, NSEC_PER_MSEC);
	/* Linux's __tcs_set_trigger(): trigger down, mode down, mode up, trigger up. */
	control = pcie_rd(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_CONTROL) & ~PCIE_TCS_TRIGGER;
	pcie_wr(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_CONTROL, control);
	delay_for_interval(1, NSEC_PER_MSEC);
	control &= ~PCIE_TCS_ACTIVE_MODE;
	pcie_wr(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_CONTROL, control);
	delay_for_interval(1, NSEC_PER_MSEC);
	control = PCIE_TCS_ACTIVE_MODE;
	pcie_wr(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_CONTROL, control);
	delay_for_interval(1, NSEC_PER_MSEC);
	pcie_wr(pcie_rsc, PCIE_TCS(tcs) + PCIE_TCS_CONTROL, control | PCIE_TCS_TRIGGER);
	for (unsigned wait = 0; wait < 100; wait++) {
		done = pcie_rd(pcie_rsc, PCIE_RSC_IRQ_STATUS) & (1u << tcs);
		if (done) {
			break;
		}
		delay_for_interval(1, NSEC_PER_MSEC);
	}
	d.irq_status_after = pcie_rd(pcie_rsc, PCIE_RSC_IRQ_STATUS);
	d.answered = done != 0;
	pcie_leave_diag(&d);
	return done != 0;
}

static bool a750_pcie_rsc_init(void);

static bool
pcie_rpmh_write(const uint32_t *addresses, const uint32_t *values, unsigned count)
{
	if (!a750_pcie_rsc_init()) {
		return false;
	}
	/* Give the sequencer a moment first: at the very start of the boot it takes a request and
	 * answers nothing (step 4, which runs later, always got its answer). */
	delay_for_interval(200, NSEC_PER_MSEC);
	for (unsigned attempt = 0; attempt < 4; attempt++) {     /* four tries */
		if (pcie_rpmh_write_tcs(PCIE_ACTIVE_TCS, addresses, values, count)) {
			return true;
		}
		delay_for_interval(20, NSEC_PER_MSEC);
	}
	return false;
}

/*
 * Step 4: the PHY's supplies. Its registers read zero without them (step 2), and the device tree
 * names what it needs; the values written here are the device tree's own.
 */
static bool a750_pcie_step4(void)
{
	struct pcie_findings f = { 0 };
	uint32_t addresses[16] = { 0 }, values[16] = { 0 };
	unsigned count = 0, rails = 0;
	bool asked, locked;

	for (unsigned r = 0; r < sizeof(pcie_regs) / sizeof(pcie_regs[0]); r++) {
		struct pcie_rail rail = { 0 };

		if (!pcie_look_up(pcie_regs[r].name, &rail) || rail.address == 0) {
			printf("pcie: 4: %s is not in the command database\n", pcie_regs[r].name);
			continue;
		}
		addresses[count] = rail.address + PCIE_VREG_VOLTAGE;
		values[count++] = pcie_regs[r].voltage_mv;
		addresses[count] = rail.address + PCIE_VREG_MODE;
		values[count++] = PCIE_PMIC5_LDO_HPM;
		addresses[count] = rail.address + PCIE_VREG_ENABLE;
		values[count++] = 1;
		rails++;
		printf("pcie: 4: %s at %#x: %u mV, high power mode, on\n", pcie_regs[r].name, rail.address,
		    pcie_regs[r].voltage_mv);
	}
	if (count == 0) {
		return false;
	}
	asked = pcie_rpmh_write(addresses, values, count);
	if (asked) {
		/* The supplies are only now up, so the domains are asked again (a GDSC whose supply
		 * was missing stays collapsed). */
		delay_for_interval(5, NSEC_PER_MSEC);
		printf("pcie: 4: after the supplies: core %s, phy %s\n",
		    pcie_power_domain_on(GCC_PCIE_GDSCR) ? "on" : "off",
		    pcie_power_domain_on(GCC_PCIE_PHY_GDSCR) ? "on" : "off");
	}
	printf("pcie: 4: %u rails asked for; RPMh %s\n", rails, asked ? "said done" : "did not answer");
	delay_for_interval(20, NSEC_PER_MSEC);

	/* Now the PHY again: with its supplies on, its registers should hold what is written. */
	locked = a750_pcie_step2();
	{
		uint32_t status = pcie_rd(pcie_phy, PCIE_PHY_STATUS_OFFSET);

		f.ok = locked ? 4 : (asked ? 3 : 1);
		f.gdscr = status;
		f.phy_gdscr = pcie_rd(pcie_phy, PCIE_PHY_POWER_DOWN);
		f.parf_words[0] = pcie_rd(pcie_parf, PARF_SYS_CTRL);
		f.parf_words[1] = pcie_rd(pcie_parf, PARF_INT_ALL_STATUS);
		pcie_leave_findings(&f);
	}
	return locked;
}


/* TLMM: one 0x1000 window per GPIO (the same layout the touch and button drivers use). */
/* the pin controller's one mapping, made by the battery driver */
extern volatile uint32_t *redwood_tlmm_base(void);

/* The gpio register bank starts one megabyte into the pinctrl region: the touch driver has always
 * used 0x0f100000 for it (giulia_s3910_hw.h: "TLMM + GPIO register bank offset"), and reading the
 * base itself aborts - which is what took the phone down on every attempt to reach PERST. */
#define PCIE_TLMM_PHYS          0x0f100000UL
#define PCIE_TLMM_SIZE          0x100000UL
#define PCIE_TLMM_GPIO(n)       ((n) * 0x1000)
/* giulia's pin registers are not the classic CFG/IN/OUT order: the reference implementation for
 * this board addresses +0 as the configuration, +4 as the output and +8 as the interrupt
 * configuration (its PERST# lives at 0x4e004 and the PDC wake bits at 0x2008/0x3008). Writing the
 * port's +8 as "output" therefore never released PERST# at all. */
#define PCIE_TLMM_OUT_OFF       0x04
#define PCIE_TLMM_INTR_CFG_OFF  0x08
#define PCIE_TLMM_CFG           0x00
#define PCIE_TLMM_OUT           0x08
#define PCIE_TLMM_CFG_OE        (1u << 9)       /* output enable */

#define PCIE_PERST_GPIO         94
#define PCIE_WAKE_GPIO          96
#define PCIE_CLKREQ_GPIO        95

/* PARF registers beyond the ones already defined (Linux pcie-qcom.c). */
#define PARF_LTSSM              0x0b0
#define PARF_AUX_CLK_CTRL       0x0b8

static vm_offset_t pcie_tlmm;

static void
pcie_gpio_output(uint32_t gpio, bool high)
{
	uint32_t cfg;

	if (pcie_tlmm == 0) {
		pcie_tlmm = ml_io_map_unmappable(PCIE_TLMM_PHYS, PCIE_TLMM_SIZE, VM_WIMG_IO);
		if (pcie_tlmm == 0) {
			printf("pcie: 5: the pinctrl cannot be mapped\n");
			return;
		}
	}
	cfg = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(gpio) + PCIE_TLMM_CFG);
	pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(gpio) + PCIE_TLMM_CFG, cfg | PCIE_TLMM_CFG_OE);
	pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(gpio) + PCIE_TLMM_OUT, high ? 1u : 0u);
	printf("pcie: 5: gpio %u: cfg %#x -> %#x, out %u\n", gpio, cfg,
	    pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(gpio) + PCIE_TLMM_CFG), high ? 1 : 0);
}

/*
 * Step 5: the endpoint. PERST# is active low, so the pin is driven high, held, and then the
 * link state machine is read: 0x11 and up means a link is up (Linux's dw_pcie link up test reads
 * the LTSSM state the same way). Only then is the endpoint's config space touched.
 */
static bool a750_pcie_step5(void)
{
	vm_offset_t ecam = 0;
	struct pcie_findings f = { 0 };
	uint32_t ltssm = 0, vendor = 0, device = 0;
	bool up = false;

	if (!pcie_map()) {
		return false;
	}
	printf("pcie: 5: parf before: sys ctrl %#x, ltssm %#x, aux clk %#x\n",
	    pcie_rd(pcie_parf, PARF_SYS_CTRL), pcie_rd(pcie_parf, PARF_LTSSM),
	    pcie_rd(pcie_parf, PARF_AUX_CLK_CTRL));

	pcie_gpio_output(PCIE_PERST_GPIO, true);
	delay_for_interval(100, NSEC_PER_MSEC);

	for (unsigned wait = 0; wait < 100; wait++) {
		ltssm = pcie_rd(pcie_parf, PARF_LTSSM) & 0x3fu;
		if (ltssm >= 0x11) {            /* L0 and above */
			up = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	printf("pcie: 5: LTSSM %#x: %s\n", ltssm, up ? "a link is up" : "no link");

	if (up) {
		ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);
		if (ecam != 0) {
			/* bus 1, device 0, function 0 on this controller (config space of the endpoint) */
			vendor = pcie_rd(ecam, 0x00) & 0xffffu;
			device = pcie_rd(ecam, 0x00) >> 16;
			printf("pcie: 5: endpoint %#x:%#x\n", vendor, device);
		} else {
			printf("pcie: 5: the endpoint's config space cannot be mapped\n");
		}
	}
	f.ok = up ? 5 : 4;
	f.gdscr = ltssm;
	f.phy_gdscr = pcie_rd(pcie_phy, PCIE_PHY_STATUS_OFFSET);
	f.parf_words[0] = vendor;
	f.parf_words[1] = device;
	f.parf_words[2] = pcie_rd(pcie_parf, PARF_SYS_CTRL);
	pcie_leave_findings(&f);
	return up;
}


/*
 * Step 5a: only reads. The previous attempt (5) wrote a pin and read the link state, and the phone
 * turned off; this one touches nothing it does not know: the PARF words that already read back
 * fine, and the two candidate link-state registers, each in its own findings slot.
 */
static bool a750_pcie_step5a(void)
{
	struct pcie_findings f = { 0 };

	if (!pcie_map()) {
		return false;
	}
	f.gdscr = pcie_rd(pcie_parf, PARF_SYS_CTRL);            /* known good */
	f.phy_gdscr = pcie_rd(pcie_parf, PARF_INT_ALL_STATUS);  /* known good */
	f.collapse = pcie_rd(pcie_parf, 0x0b0);
	f.cbcr0 = pcie_rd(pcie_parf, 0x0b8);
	f.cbcr1 = pcie_rd(pcie_parf, 0x0a0);
	f.ra[0] = pcie_rd(pcie_parf, 0x2a4);
	f.ra[1] = pcie_rd(pcie_parf, 0x2a0);
	f.ra[2] = pcie_rd(pcie_phy, PCIE_PHY_STATUS_OFFSET);
	f.ra[3] = pcie_rd(pcie_phy, PCIE_PHY_POWER_DOWN);
	f.ra[4] = pcie_rd(pcie_gcc, GCC_CLK_CBCR1);
	f.ra[5] = pcie_rd(pcie_gcc, GCC_GDSC_COLLAPSE);
	f.ok = 51;
	pcie_leave_findings(&f);
	printf("pcie: 5a: parf 0x0 %#x, 0xb0 %#x, 0xb8 %#x, 0xa0 %#x, 0x2a4 %#x, 0x2a0 %#x\n",
	    f.gdscr, f.collapse, f.cbcr0, f.cbcr1, f.ra[0], f.ra[1]);
	return true;
}


/*
 * The least this driver can do: map the windows and read two registers that read back fine in
 * every run so far. Nothing is written. The point is to know whether merely reading the PCIe
 * windows leaves the boot alone (the earlier steps wrote clocks and resets, and the system never
 * came up afterwards).
 */
static bool a750_pcie_read_only(void)
{
	struct pcie_findings f = { 0 };

	if (!pcie_map()) {
		return false;
	}
	f.gdscr = pcie_rd(pcie_parf, PARF_SYS_CTRL);
	f.phy_gdscr = pcie_rd(pcie_parf, PARF_INT_ALL_STATUS);
	f.collapse = pcie_rd(pcie_gcc, GCC_CLK_CBCR0);
	f.cbcr0 = pcie_rd(pcie_gcc, GCC_CLK_CBCR1);
	f.cbcr1 = pcie_rd(pcie_gcc, GCC_GDSC_COLLAPSE);
	f.ok = 100;
	pcie_leave_findings(&f);
	printf("pcie: 100: read only: parf %#x/%#x, gcc cbcr0 %#x cbcr1 %#x collapse %#x\n",
	    f.gdscr, f.phy_gdscr, f.collapse, f.cbcr0, f.cbcr1);
	return true;
}


/*
 * Read only, and nothing else: what the boot loader left. The first write-free probe showed the
 * PARF block answering (0x2000361c) with its clocks already on (cbcr1 bit 6), so the boot loader
 * has set this controller up - which is why the steps that wrote clocks and resets left it
 * answering zero. Here the link state is read, and only if it says up is the endpoint's config
 * space touched.
 */
static bool a750_pcie_probe_only(void)
{
	struct pcie_findings f = { 0 };
	uint32_t ltssm = 0;

	if (!pcie_map()) {
		return false;
	}
	f.gdscr = pcie_rd(pcie_parf, PARF_SYS_CTRL);            /* 0x000 */
	f.phy_gdscr = pcie_rd(pcie_parf, 0x0b0);                /* LTSSM? */
	f.collapse = pcie_rd(pcie_parf, 0x0b8);                 /* aux clock control? */
	f.cbcr0 = pcie_rd(pcie_parf, PARF_INT_ALL_STATUS);      /* 0x224 */
	f.cbcr1 = pcie_rd(pcie_parf, 0x0a0);
	f.ra[0] = pcie_rd(pcie_parf, 0x2a4);
	f.ra[1] = pcie_rd(pcie_parf, 0x2a0);
	f.ra[2] = pcie_rd(pcie_phy, PCIE_PHY_STATUS_OFFSET);
	f.ra[3] = pcie_rd(pcie_phy, PCIE_PHY_POWER_DOWN);
	f.ra[4] = pcie_rd(pcie_gcc, GCC_CLK_CBCR1);
	f.ra[5] = pcie_rd(pcie_gcc, GCC_GDSC_COLLAPSE);
	f.ok = 101;

	ltssm = f.phy_gdscr & 0x3fu;
	if (ltssm >= 0x11) {
		/* The link is up: the endpoint answers at bus 1 on this controller's ECAM. */
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			f.parf_words[0] = pcie_rd(ecam, 0x00);
			f.parf_words[1] = pcie_rd(ecam, 0x08);
			f.parf_words[2] = pcie_rd(ecam, 0x2c);  /* subsystem id */
			f.parf_words[3] = pcie_rd(ecam, 0x34);
		}
	}
	pcie_leave_findings(&f);
	printf("pcie: 101: parf %#x ltssm? %#x aux? %#x int %#x a0 %#x; ecam id %#x\n",
	    f.gdscr, f.phy_gdscr, f.collapse, f.cbcr0, f.cbcr1, f.parf_words[0]);
	return true;
}


#define PCIE_SWEEP_OFFSET 0x300
#define PCIE_SWEEP_WORDS  32

/*
 * Read only: the first 32 words of the PARF window and of the controller's DBI window, left in the
 * shared page (offset 0x300) for the loader to show. The offsets the port guessed (0xb0 and up)
 * answered 0x80000000, which is the bus saying "no register there", so the map is worth having.
 */
static bool a750_pcie_sweep(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t page = pcie_shared_page();
	vm_offset_t dbi;

	if (page == 0 || !pcie_map()) {
		return false;
	}
	for (unsigned i = 0; i < PCIE_SWEEP_WORDS; i++) {
		uint32_t value = pcie_rd(pcie_parf, 4 * i);

		memcpy((void *)(page + PCIE_SWEEP_OFFSET + 4 * i), &value, 4);
	}
	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	if (dbi != 0) {
		for (unsigned i = 0; i < PCIE_SWEEP_WORDS; i++) {
			uint32_t value = pcie_rd(dbi, 4 * i);

			memcpy((void *)(page + PCIE_SWEEP_OFFSET + 0x100 + 4 * i), &value, 4);
		}
	}
	f.ok = 102;
	f.ra[0] = dbi != 0 ? 1 : 0;
	pcie_leave_findings(&f);
	printf("pcie: 102: sweep written (dbi %s)\n", dbi != 0 ? "mapped" : "not mapped");
	return true;
}


/*
 * Read only: the link control and status registers of the DesignWare core (DBI 0x80..0x8c) and,
 * if the link says it is up, the endpoint's own vendor/device id at bus 1 of this controller.
 */
static bool a750_pcie_link_read(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;

	if (!pcie_map()) {
		return false;
	}
	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	if (dbi == 0) {
		printf("pcie: 103: the DBI window cannot be mapped\n");
		return false;
	}
	f.gdscr = pcie_rd(dbi, 0x80);           /* LINK_CONTROL_STATUS */
	f.phy_gdscr = pcie_rd(dbi, 0x84);
	f.collapse = pcie_rd(dbi, 0x88);        /* SLOT_CAP */
	f.cbcr0 = pcie_rd(dbi, 0x8c);
	f.cbcr1 = pcie_rd(dbi, 0x0);            /* vendor/device, as a check */
	f.ra[0] = pcie_rd(dbi, 0x7c);           /* LINK_CAP */
	f.ok = 103;
	/* bit 13 of the link status: the data link layer is active (a link is up) */
	if (f.gdscr & (1u << 13)) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			f.parf_words[0] = pcie_rd(ecam, 0x00);
			f.parf_words[1] = pcie_rd(ecam, 0x08);
		}
		f.ok = 104;
	}
	pcie_leave_findings(&f);
	printf("pcie: 103: link status %#x (dl active %u), link cap %#x, endpoint %#x\n", f.gdscr,
	    (f.gdscr >> 13) & 1u, f.ra[0], f.parf_words[0]);
	return true;
}


/*
 * Step 6, from Linux's pcie-qcom.c (ops_2_3_2, which is what sm8550 - and so this phone - uses):
 *
 *   PARF_PHY_CTRL 0x40: clear PHY_TEST_PWR_DOWN (bit 0), "force PHY out of its lowest power state"
 *   PARF_LTSSM    0x1b0: set LTSSM_EN (bit 8)                -- enable link training
 *   PARF_LTSSM low 6 bits are the state; 0x11 (L0) is a link.
 *
 * (The earlier guess of 0xb0 was the wrong address: 0x1b0 is the register.)
 */
#define PCIE_PARF_PHY_CTRL      0x40
#define PCIE_PARF_LTSSM         0x1b0
#define PCIE_PARF_LTSSM_EN      (1u << 8)
#define PCIE_PARF_LTSSM_STATE   0x3fu

static bool a750_pcie_start_link(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, state = 0;
	bool link = false;

	if (!pcie_map()) {
		return false;
	}
	value = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	f.gdscr = value;                        /* before */
	printf("pcie: 6: PARF_LTSSM before %#x\n", value);

	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);
	printf("pcie: 6: PHY_CTRL %#x -> %#x\n", value, pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL));

	value = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	pcie_wr(pcie_parf, PCIE_PARF_LTSSM, value | PCIE_PARF_LTSSM_EN);
	delay_for_interval(2, NSEC_PER_MSEC);
	printf("pcie: 6: PARF_LTSSM after %#x\n", pcie_rd(pcie_parf, PCIE_PARF_LTSSM));

	for (unsigned wait = 0; wait < 200; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	f.phy_gdscr = state;
	printf("pcie: 6: LTSSM state %#x: %s\n", state, link ? "a link is up" : "still training");

	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	f.collapse = dbi != 0 ? pcie_rd(dbi, 0x80) : 0;
	f.cbcr0 = dbi != 0 ? pcie_rd(dbi, 0x0) : 0;
	f.ok = link ? 6 : 5;
	if (link) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			f.parf_words[0] = pcie_rd(ecam, 0x00);
			f.parf_words[1] = pcie_rd(ecam, 0x08);
			f.parf_words[2] = pcie_rd(ecam, 0x04);
		}
	}
	pcie_leave_findings(&f);
	printf("pcie: 6: DBI 0x80 %#x, endpoint id %#x\n", f.collapse, f.parf_words[0]);
	return link;
}


/* The candidate RPMh names for the WLAN rails (Linux formats them "smp%s%d" / "ldo%s%d" from the
 * pmic id, and this board's are pm_v6c_s1..s6, pm_v8_s4, pm_v6c_l3, pm_humu_l15). Read only. */
static const char *pcie_wlan_names[] = {
	"smpv6c1", "smpv6c2", "smpv6c3", "smpv6c6",
	"smpv84",  "smpv8 4", "ldov6c3", "ldohumu15",
	"smps1",   "smps4",   "smps6",   "ldo15", "ldo3",
};

static bool a750_pcie_wlan_probe(void)
{
	struct pcie_rail rails[16] = { 0 };
	vm_offset_t page = pcie_shared_page();
	unsigned found = 0;

	if (page == 0) {
		return false;
	}
	for (unsigned i = 0; i < sizeof(pcie_wlan_names) / sizeof(pcie_wlan_names[0]); i++) {
		if (pcie_look_up(pcie_wlan_names[i], &rails[found])) {
			found++;
		}
	}
	memcpy((void *)(page + 0x400), &found, sizeof(found));
	memcpy((void *)(page + 0x404), rails, sizeof(struct pcie_rail) * found);
	printf("pcie: 110: %u of %u WLAN rail names found\n", found,
	    (unsigned)(sizeof(pcie_wlan_names) / sizeof(pcie_wlan_names[0])));
	return true;
}


#define PCIE_LIST_OFFSET 0x400
#define PCIE_LIST_MAX    48

struct pcie_list_entry {
	char name[8];
	uint32_t address;
};

/*
 * Read only: every resource in the boot loader's database whose name begins with a regulator
 * prefix, so the naming this platform uses for its PMIC rails is known instead of guessed.
 */
static bool a750_pcie_cmddb_list(void)
{
	struct pcie_list_entry entries[PCIE_LIST_MAX] = { 0 };
	vm_offset_t page = pcie_shared_page();
	unsigned found = 0;

	if (page == 0 || pcie_cmd_db == NULL) {
		if (pcie_cmd_db == NULL) {
			pcie_cmd_db = (const struct pcie_cmd_db_header *)ml_io_map_unmappable(PCIE_CMD_DB_PHYS,
			    PCIE_CMD_DB_SIZE, VM_WIMG_WCOMB);
		}
		if (page == 0 || pcie_cmd_db == NULL) {
			return false;
		}
	}
	for (unsigned s = 0; s < 8 && found < PCIE_LIST_MAX; s++) {
		const struct pcie_cmd_db_slave *slave = &pcie_cmd_db->slave[s];
		const struct pcie_cmd_db_entry *entry;

		if (slave->id == 0 || slave->count > 512) {
			continue;
		}
		entry = (const struct pcie_cmd_db_entry *)(pcie_cmd_db->data + slave->header_offset);
		for (unsigned i = 0; i < slave->count && found < PCIE_LIST_MAX; i++) {
			if (entry[i].id[0] == 's' && entry[i].id[1] == 'm' && entry[i].id[2] == 'p') {
				/* smp... */
			} else if (entry[i].id[0] == 'l' && entry[i].id[1] == 'd' && entry[i].id[2] == 'o') {
				/* ldo... */
			} else {
				continue;
			}
			memcpy(entries[found].name, entry[i].id, 8);
			entries[found].address = entry[i].address;
			found++;
		}
	}
	memcpy((void *)(page + PCIE_LIST_OFFSET), &found, 4);
	memcpy((void *)(page + PCIE_LIST_OFFSET + 4), entries, sizeof(entries[0]) * found);
	printf("pcie: 111: %u regulator resources listed\n", found);
	return true;
}


/* The WLAN rails, from the device tree's cnss node and the database's single-letter names.
 * The voltages are inside the ranges the device tree declares for each rail. */
static const struct pcie_reg_request pcie_wlan_regs[] = {
	/* the batch that the comparison run was answered with, first: the PHY's three LDOs (they
	 * are already at these values, so asking again changes nothing), then the endpoint's rails */
	{ "ldoi3", 1200 },
	{ "ldoi1", 880 },
	{ "ldoe3", 900 },
	/* the exact voltages from the device tree's qcom,vdd-wlan-*-config overrides (and its PDC
	 * table): the first attempt used values merely inside the allowed range and several were
	 * too high, which is a good reason for the chip to draw too much and the phone to reset */
	{ "ldoc3", 1200 },      /* vdd-wlan-io12: 0x124f80 */
	{ "smpc6", 1864 },      /* vdd-wlan-rfa1: 0x1c7140 */
	{ "smpc1", 1315 },      /* vdd-wlan-rfa2: 0x1414a0 */
	{ "smpc3", 916 },       /* vdd-wlan-dig:  0xdfa20  */
	{ "smpc2", 976 },       /* vdd-wlan-aon:  0xee480  */
	{ "smpi4", 940 },       /* vdd-wlan:      0xe57e0  */
	/* the seventh rail, from the device tree: vdd-wlan-io is pm_humu_l15, that is ldob15, and it
	 * was the one missing - always on in Android (1800 mV), and the chip's IO domain without it
	 * draws what it should not the moment PERST is released */
	{ "ldob15", 1800 },
};

/*
 * Step 7: the endpoint's supplies, and nothing else - no pin is touched and the link is not
 * started (the last time a pin was driven before the endpoint had power, the phone turned off).
 */
static bool a750_pcie_wlan_power(void)
{
	struct pcie_findings f = { 0 };
	/* eighteen commands for six rails: three registers each (the first version had sixteen
	 * slots and wrote past the end, which is why no batch was ever answered) */
	uint32_t addresses[32] = { 0 }, values[32] = { 0 };
	unsigned count = 0, rails = 0;
	bool asked;

	if (!pcie_map() || !a750_pcie_rsc_init()) {
		return false;
	}
	for (unsigned r = 0; r < sizeof(pcie_wlan_regs) / sizeof(pcie_wlan_regs[0]); r++) {
		struct pcie_rail rail = { 0 };

		if (!pcie_look_up(pcie_wlan_regs[r].name, &rail) || rail.address == 0) {
			printf("pcie: 7: %s is not in the database\n", pcie_wlan_regs[r].name);
			continue;
		}
		addresses[count] = rail.address + PCIE_VREG_VOLTAGE;
		values[count++] = pcie_wlan_regs[r].voltage_mv;
		addresses[count] = rail.address + PCIE_VREG_MODE;
		values[count++] = PCIE_PMIC5_LDO_HPM;
		addresses[count] = rail.address + PCIE_VREG_ENABLE;
		values[count++] = 1;
		rails++;
		printf("pcie: 7: %s at %#x: %u mV, on\n", pcie_wlan_regs[r].name, rail.address,
		    pcie_wlan_regs[r].voltage_mv);
	}
	if (count == 0) {
		f.ok = 6;
		pcie_leave_findings(&f);
		return false;
	}
	/* A TCS takes sixteen commands, and six rails need eighteen: in two batches. */
	{
		unsigned done = 0;

		/* nine commands a batch: three rails, which is what step 4 proved the sequencer takes */
		unsigned batches_ok = 0, batches = 0;

		asked = true;
		while (done < count && asked) {
			unsigned batch;

			batch = count - done > 9 ? 9 : count - done;

			asked = pcie_rpmh_write(addresses + done, values + done, batch);
			batches++;
			if (asked) {
				batches_ok++;
			}
			done += batch;
		}
		f.gdscr = (batches_ok << 16) | count;
	}
	f.ok = asked ? 7 : 6;
	f.phy_gdscr = asked ? 1 : 0;
	pcie_leave_findings(&f);
	printf("pcie: 7: %u rails, %u commands in batches; RPMh %s\n", rails, count,
	    asked ? "said done" : "did not answer");
	return asked;
}


/*
 * A controlled comparison, in one boot and on the same sequencer: first the three LDOs the PHY
 * needs (these have been answered), then three of the endpoint's SMPS rails (these have not), so
 * that the difference is the resource and not the moment.
 */
static bool a750_pcie_compare(void)
{
	struct pcie_findings f = { 0 };
	struct { const char *name; uint32_t mv; bool ldo; } rails[] = {
		{ "ldoi3", 1200, true },  { "ldoi1", 912, true },  { "ldoe3", 900, true },
		{ "smpc6", 1904, false }, { "smpc1", 1348, false }, { "smpc3", 952, false },
	};
	uint32_t addresses[16] = { 0 }, values[16] = { 0 };
	unsigned count = 0;
	bool ldo_ok, smps_ok;

	if (!pcie_map()) {
		return false;
	}
	/* the three LDOs */
	for (unsigned r = 0; r < 3; r++) {
		struct pcie_rail rail = { 0 };

		if (!pcie_look_up(rails[r].name, &rail) || rail.address == 0) {
			continue;
		}
		addresses[count] = rail.address + PCIE_VREG_VOLTAGE; values[count++] = rails[r].mv;
		addresses[count] = rail.address + PCIE_VREG_MODE;    values[count++] = PCIE_PMIC5_LDO_HPM;
		addresses[count] = rail.address + PCIE_VREG_ENABLE;  values[count++] = 1;
	}
	ldo_ok = pcie_rpmh_write(addresses, values, count);
	printf("pcie: 13: the PHY's LDOs: RPMh %s\n", ldo_ok ? "answered" : "did not answer");

	/* the same three commands, for the endpoint's SMPS rails instead */
	count = 0;
	for (unsigned r = 3; r < 6; r++) {
		struct pcie_rail rail = { 0 };

		if (!pcie_look_up(rails[r].name, &rail) || rail.address == 0) {
			continue;
		}
		addresses[count] = rail.address + PCIE_VREG_VOLTAGE; values[count++] = rails[r].mv;
		addresses[count] = rail.address + PCIE_VREG_MODE;    values[count++] = PCIE_PMIC5_LDO_HPM;
		addresses[count] = rail.address + PCIE_VREG_ENABLE;  values[count++] = 1;
	}
	delay_for_interval(20, NSEC_PER_MSEC);
	smps_ok = pcie_rpmh_write(addresses, values, count);
	printf("pcie: 13: the endpoint's SMPS: RPMh %s\n", smps_ok ? "answered" : "did not answer");

	f.ok = ldo_ok ? (smps_ok ? 133 : 131) : 130;
	f.gdscr = ldo_ok ? 1 : 0;
	f.phy_gdscr = smps_ok ? 1 : 0;
	pcie_leave_findings(&f);
	return ldo_ok || smps_ok;
}


/* DRV level registers (rpmh-rsc.c, v3.0 layout) */
#define PCIE_DRV_SOLVER_CONFIG   0x04
#define PCIE_DRV_PRNT_CHLD_CONFIG 0x0c
#define PCIE_DRV_NUM_TCS_MASK    0x3fu
#define PCIE_DRV_NUM_TCS_SHIFT   6
#define PCIE_DRV_NCPT_MASK       0x1fu
#define PCIE_DRV_NCPT_SHIFT      27

struct pcie_rsc_state {
	uint32_t prnt_chld;
	uint32_t num_tcs;
	uint32_t ncpt;
	uint32_t active_mask;
	uint32_t irq_enable_readback;
	bool ready;
};

static struct pcie_rsc_state pcie_rsc_state;

/*
 * What Linux's rpmh_probe_tcs_config() and rpmh_rsc_probe() do, in the order they do it: find how
 * many TCSes the DRV has and how many commands each takes, work out which group "active" is from
 * the device tree's qcom,tcs-config, and enable the interrupt for exactly that group.
 */
static bool a750_pcie_rsc_init(void)
{
	uint32_t value;

	if (pcie_rsc_state.ready) {
		return true;
	}
	if (!pcie_rsc_ready()) {
		return false;
	}
	pcie_rsc_state.prnt_chld = pcie_rd(pcie_rsc, PCIE_DRV_PRNT_CHLD_CONFIG);
	pcie_rsc_state.num_tcs = (pcie_rsc_state.prnt_chld >> PCIE_DRV_NUM_TCS_SHIFT) & PCIE_DRV_NUM_TCS_MASK;
	pcie_rsc_state.ncpt = (pcie_rsc_state.prnt_chld >> PCIE_DRV_NCPT_SHIFT) & PCIE_DRV_NCPT_MASK;
	/* WAKE 3, ACTIVE 2, SLEEP 2, CONTROL 0: active starts at 3 and has two */
	pcie_rsc_state.active_mask = 0x3u << 3;
	value = pcie_rd(pcie_rsc, PCIE_TCS_BASE);
	pcie_wr(pcie_rsc, PCIE_TCS_BASE, value | pcie_rsc_state.active_mask);
	pcie_rsc_state.irq_enable_readback = pcie_rd(pcie_rsc, PCIE_TCS_BASE);
	pcie_rsc_state.ready = true;
	printf("pcie: 14: the sequencer: parent/child %#x, %u TCSes, %u commands each;"
	    " active mask %#x; irq enable was %#x, now %#x\n",
	    pcie_rsc_state.prnt_chld, pcie_rsc_state.num_tcs, pcie_rsc_state.ncpt,
	    pcie_rsc_state.active_mask, value, pcie_rsc_state.irq_enable_readback);
	return true;
}

/* pcie=140: the initialization only, then one batch of nine commands (the three PHY LDOs). */
static bool a750_pcie_rsc_test(void)
{
	struct pcie_findings f = { 0 };
	struct pcie_reg_request rails[] = { { "ldoi3", 1200 }, { "ldoi1", 880 }, { "ldoe3", 900 } };
	uint32_t addresses[16] = { 0 }, values[16] = { 0 };
	unsigned count = 0;
	bool asked;

	if (!pcie_map() || !a750_pcie_rsc_init()) {
		return false;
	}
	for (unsigned r = 0; r < 3; r++) {
		struct pcie_rail rail = { 0 };

		if (!pcie_look_up(rails[r].name, &rail) || rail.address == 0) {
			continue;
		}
		addresses[count] = rail.address + PCIE_VREG_VOLTAGE; values[count++] = rails[r].voltage_mv;
		addresses[count] = rail.address + PCIE_VREG_MODE;    values[count++] = PCIE_PMIC5_LDO_HPM;
		addresses[count] = rail.address + PCIE_VREG_ENABLE;  values[count++] = 1;
	}
	asked = pcie_rpmh_write(addresses, values, count);
	f.ok = asked ? 141 : 140;
	f.gdscr = pcie_rsc_state.prnt_chld;
	f.phy_gdscr = pcie_rsc_state.irq_enable_readback;
	f.collapse = count;
	pcie_leave_findings(&f);
	printf("pcie: 14: %u commands: RPMh %s\n", count, asked ? "answered" : "did not answer");
	return asked;
}


/*
 * The whole thing, in the order hardware wants it: the rails first (the endpoint has no power
 * otherwise), then PERST# released, then the PHY out of its lowest state, then link training, and
 * only once the link says it is up is the endpoint's config space read.
 */
static bool a750_pcie_bring_up(void)
{
	struct pcie_findings f = { 0 };
	uint32_t value, state = 0, dbi80 = 0, vendor = 0;
	bool powered, link = false;

	if (!pcie_map()) {
		return false;
	}
	powered = a750_pcie_wlan_power();
	printf("pcie: 15: the supplies: %s\n", powered ? "all on" : "not all answered");
	delay_for_interval(20, NSEC_PER_MSEC);

	/* PERST# released (the pin is active low, so it is driven high) */
	pcie_gpio_output(PCIE_PERST_GPIO, true);
	delay_for_interval(100, NSEC_PER_MSEC);

	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);

	value = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	pcie_wr(pcie_parf, PCIE_PARF_LTSSM, value | PCIE_PARF_LTSSM_EN);
	printf("pcie: 15: LTSSM enabled (%#x -> %#x)\n", value, pcie_rd(pcie_parf, PCIE_PARF_LTSSM));

	for (unsigned wait = 0; wait < 200; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	{
		vm_offset_t dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);

		if (dbi != 0) {
			dbi80 = pcie_rd(dbi, 0x80);
		}
	}
	if (link || (dbi80 & (1u << 13))) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		link = true;
		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
			f.parf_words[1] = pcie_rd(ecam, 0x08);
			f.parf_words[2] = pcie_rd(ecam, 0x2c);
		}
	}
	f.ok = link ? 150 : 149;
	f.gdscr = state;
	f.phy_gdscr = dbi80;
	f.parf_words[0] = vendor;
	printf("pcie: 15: LTSSM %#x, link status %#x, endpoint %#x (%s:%s)\n", state, dbi80, vendor,
	    "up" , link ? "yes" : "no");
	pcie_leave_findings(&f);
	return link;
}


/* Read only: what the boot loader left on the endpoint's three pins (perst, clkreq, wake). If
 * PERST# is already high, the port never needs to drive it - which matters, because both times
 * this driver wrote it the phone turned off. */
#define PCIE_GPIO_OUT  0x08
static bool a750_pcie_gpio_read(void)
{
	struct pcie_findings f = { 0 };
	uint32_t gpio[3] = { PCIE_PERST_GPIO, PCIE_CLKREQ_GPIO, PCIE_WAKE_GPIO };

	if (pcie_tlmm == 0) {
		/* the battery driver maps this window already; borrowing its mapping is the difference
		 * between a read that works (it does this every few seconds) and one that resets the
		 * phone (a second mapping of the same range from here, which always did) */
		volatile uint32_t *borrowed = redwood_tlmm_base();

		if (borrowed != NULL) {
			pcie_tlmm = (vm_offset_t)(uintptr_t)borrowed;
		} else {
			pcie_tlmm = ml_io_map_unmappable(PCIE_TLMM_PHYS, PCIE_TLMM_SIZE, VM_WIMG_IO);
		}
	}
	if (pcie_tlmm == 0) {
		return false;
	}
	for (unsigned i = 0; i < 3; i++) {
		uint32_t cfg = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(gpio[i]) + PCIE_TLMM_CFG);
		uint32_t in = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(gpio[i]) + 0x04);
		uint32_t out = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(gpio[i]) + PCIE_GPIO_OUT);

		f.parf_words[i] = (in & 1u) | ((cfg & 0x3ffu) << 1) | ((out & 1u) << 16);
		printf("pcie: 15a: gpio %u: cfg %#x, in %#x (level %u), out %#x\n", gpio[i], cfg, in,
		    in & 1u, out);
	}
	f.ok = 151;
	pcie_leave_findings(&f);
	return true;
}


/*
 * The same bring-up without touching a single pin: both times this driver read or wrote the
 * endpoint's three TLMM lines the phone turned off, and the boot loader almost certainly left
 * PERST# released already. If that is so, enabling the link is all that is left to do.
 */
static bool a750_pcie_link_no_gpio(void)
{
	struct pcie_findings f = { 0 };
	uint32_t value, state = 0, dbi80 = 0, vendor = 0, dbiid = 0;
	bool powered, link = false;

	if (!pcie_map()) {
		return false;
	}
	powered = a750_pcie_wlan_power();
	printf("pcie: 15b: the supplies: %s\n", powered ? "all on" : "not all answered");
	delay_for_interval(50, NSEC_PER_MSEC);

	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);
	value = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	pcie_wr(pcie_parf, PCIE_PARF_LTSSM, value | PCIE_PARF_LTSSM_EN);
	printf("pcie: 15b: PHY_CTRL %#x, LTSSM %#x -> %#x\n", pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL),
	    value, pcie_rd(pcie_parf, PCIE_PARF_LTSSM));

	for (unsigned wait = 0; wait < 300; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	{
		vm_offset_t dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);

		if (dbi != 0) {
			dbi80 = pcie_rd(dbi, 0x80);
			dbiid = pcie_rd(dbi, 0x0);
		}
	}
	if (link || (dbi80 & (1u << 13))) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		link = true;
		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
			f.parf_words[1] = pcie_rd(ecam, 0x08);
		}
	}
	f.ok = link ? 152 : 151;
	f.gdscr = state;
	f.phy_gdscr = dbi80 & 0xffffu;
	f.cbcr0 = dbi80;
	f.parf_words[0] = vendor;
	f.parf_words[2] = dbiid;
	printf("pcie: 15b: LTSSM %#x, DBI id %#x, link %#x, endpoint %#x\n", state, dbiid, dbi80, vendor);
	pcie_leave_findings(&f);
	return link;
}


/* DesignWare core registers (pcie-designware.h). The root complex has to be told what it is and
 * how wide its link is before the link state machine is let loose; the port skipped this and the
 * phone fell into the diagnostic mode instead of training. */
#define PCIE_DBI_PORT_LINK_CONTROL      0x710
#define PCIE_DBI_LINK_WIDTH_SPEED       0x80c
#define PCIE_DBI_RO_WR_EN               0x8bc
#define PCIE_PORT_LINK_FAST_LINK_MODE   (1u << 7)
#define PCIE_PORT_LINK_DLL_LINK_EN      (1u << 5)
/* The stock profile's initial training lane field is GEN2_CTRL[12:8] on 0x80c (mask 0x1f00,
 * expected 0x100); the port wrote bits 4-9 of the same register, which is a different field and
 * leaves the width negotiation in Config.LinkwidthStart. */
/* 0x710's link mode lives at bits [21:16] (the reference validates it against the advertised
 * width: 1 for x1, 3 for x2). The port wrote bits 4-9 of the same register, which is a different
 * field, and left the link mode as the boot loader had it. */
#define PCIE_PORT_LINK_MODE_SHIFT       16
#define PCIE_PORT_LINK_MODE_MASK        (0x3fu << PCIE_PORT_LINK_MODE_SHIFT)
#define PCIE_LOGIC_LINK_WIDTH_MASK      0x1f00u
#define PCIE_LOGIC_LINK_WIDTH_SHIFT     8
#define PCIE_LOGIC_NUM_LANES            1u      /* the endpoint is a single lane */

static bool a750_pcie_rc_setup(vm_offset_t dbi, struct pcie_findings *f)
{
	uint32_t cap, port, gen2, misc, value;
	unsigned width, secondary;

	if (dbi == 0) {
		return false;
	}
	cap = pcie_rd(dbi, 0x7c);               /* LNKCAP: advertised width */
	port = pcie_rd(dbi, PCIE_DBI_PORT_LINK_CONTROL);
	gen2 = pcie_rd(dbi, PCIE_DBI_LINK_WIDTH_SPEED);
	misc = pcie_rd(dbi, PCIE_DBI_RO_WR_EN);
	f->parf_words[3] = port;
	f->ra[0] = gen2;
	width = (cap >> 4) & 0x3f;
	if ((cap & 15) != 3 || (width != 1 && width != 2) || (port & 0xa0u) != 0x20u) {
		printf("pcie: rc: unexpected capabilities cap %#x port %#x\n", cap, port);
	}
	/* one lane, exactly what the advertised width above requires */
	if (((port >> PCIE_PORT_LINK_MODE_SHIFT) & 0x3f) != 1) {
		uint32_t fixed = (port & ~PCIE_PORT_LINK_MODE_MASK) |
		    (1u << PCIE_PORT_LINK_MODE_SHIFT);

		pcie_wr(dbi, PCIE_DBI_PORT_LINK_CONTROL, fixed);
		port = pcie_rd(dbi, PCIE_DBI_PORT_LINK_CONTROL);
	}
	f->collapse = cap;
	f->parf_sys_ctrl = port;

	/* initial training lanes: GEN2_CTRL[12:8] = 1, exactly as the stock module does */
	value = gen2 & ~PCIE_LOGIC_LINK_WIDTH_MASK;
	value |= PCIE_LOGIC_NUM_LANES << PCIE_LOGIC_LINK_WIDTH_SHIFT;
	pcie_wr(dbi, PCIE_DBI_LINK_WIDTH_SPEED, value);

	/* the optional DT overrides this board does not have are cleared, per the stock profile */
	value = pcie_rd(dbi, 0x890);
	pcie_wr(dbi, 0x890, (value & ~(3u << 24)) & ~1u);       /* Gen3 shadow, ZRXDC_NONCOMPL */
	value = pcie_rd(dbi, 0x8a8);
	pcie_wr(dbi, 0x8a8, value & ~0xffff00u);                /* EQ request vector = 0 */
	value = pcie_rd(dbi, 0x8ac);
	pcie_wr(dbi, 0x8ac, value & ~31u);                      /* T_MIN_PHASE23 = 0 */

	/* the secondary PCIe capability's link control 2 preset word */
	secondary = 0;
	value = 0x100;
	for (unsigned n = 0; n < 480; n++) {
		uint32_t header;
		unsigned next;

		if (value < 0x100 || value > 0xffc || (value & 3)) {
			break;
		}
		header = pcie_rd(dbi, value);
		if (header == 0 || header == 0xffffffffu) {
			break;
		}
		if ((header & 0xffff) == 0x19) {
			secondary = value;
			break;
		}
		next = (header >> 20) & 0xfff;
		if (next == value) {
			break;
		}
		value = next;
	}
	if (secondary != 0 && secondary <= 0xff0) {
		pcie_wr(dbi, PCIE_DBI_RO_WR_EN, 1);
		pcie_wr(dbi, secondary + 12, 0x55555555u);
		pcie_wr(dbi, PCIE_DBI_RO_WR_EN, misc);
	}

	/* device control: maximum read request size 5, status bits untouched */
	value = pcie_rd(dbi, 0x78);
	if (value != 0xffffffffu) {
		uint32_t control = (value & 0x8fff) | 0x5000u;

		pcie_wr(dbi, 0x78, control);
	}

	f->cbcr1 = pcie_rd(dbi, 0x80c);
	printf("pcie: rc: cap %#x port %#x -> 0x80c %#x, preset at %#x\n", cap, port, f->cbcr1,
	    secondary);
	return true;
}

static bool a750_pcie_full_bring_up(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, state = 0, link_status = 0, vendor = 0;
	bool powered, link = false;

	if (!pcie_map()) {
		return false;
	}
	powered = a750_pcie_wlan_power();
	printf("pcie: 16: supplies %s\n", powered ? "on" : "not all answered");
	delay_for_interval(20, NSEC_PER_MSEC);

	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	a750_pcie_rc_setup(dbi, &f);

	/* PHY out of its lowest state, then the link state machine */
	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);
	value = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	pcie_wr(pcie_parf, PCIE_PARF_LTSSM, value | PCIE_PARF_LTSSM_EN);
	printf("pcie: 16: LTSSM %#x -> %#x\n", value, pcie_rd(pcie_parf, PCIE_PARF_LTSSM));

	for (unsigned wait = 0; wait < 400; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (dbi != 0) {
			link_status = pcie_rd(dbi, 0x80);
			if (link_status & (1u << 13)) {          /* data link layer active */
				link = true;
				break;
			}
		}
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	if (link && dbi != 0) {
		/* bus 1 on this controller: the endpoint's own config space */
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
			f.parf_words[1] = pcie_rd(ecam, 0x08);
			f.parf_words[2] = pcie_rd(ecam, 0x2c);
		}
	}
	f.ok = link ? 160 : 159;
	f.gdscr = state;
	f.phy_gdscr = link_status;
	f.cbcr0 = dbi != 0 ? pcie_rd(dbi, 0x0) : 0;
	f.parf_words[0] = vendor;
	printf("pcie: 16: LTSSM %#x, link %#x (%s), endpoint %#x\n", state, link_status,
	    link ? "UP" : "down", vendor);
	pcie_leave_findings(&f);
	return link;
}


/* dt: reg "pcie_sm" at 0x1d07000, and qcom,pcie-sm-branch-offset 0x1000 with 0x1090 as the start */
#define PCIE_SM_PHYS    0x1d07000UL
#define PCIE_SM_SIZE    0x7000UL
#define PCIE_SM_BRANCH  0x1000
#define PCIE_SM_START   0x1090

/* The PCIe subsystem manager sequence the device tree gives (dt: qcom,pcie-sm-seq): the block
 * at pcie_sm connects the PHY's pipe clock to the controller, and the port never wrote it,
 * which is the best explanation for the controller hanging when the link was enabled. */
static const uint32_t pcie_sm_sequence[] = {
	0x1c018081,
	0x70074002,
	0x50028000,
	0x28007003,
	0x80804002,
	0x70021c01,
	0x18001802,
	0x70005000,
	0x10004000,
	0x80814002,
	0x18001c01,
	0x1c018080,
	0x00000100,
};

static bool a750_pcie_sm_write(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t sm;
	uint32_t before, after;

	if (!pcie_map()) {
		return false;
	}
	sm = ml_io_map_unmappable(PCIE_SM_PHYS, PCIE_SM_SIZE, VM_WIMG_WCOMB);
	if (sm == 0) {
		printf("pcie: 17: the subsystem manager cannot be mapped\n");
		return false;
	}
	before = pcie_rd(sm, PCIE_SM_START);
	f.gdscr = before;
	for (unsigned i = 0; i < sizeof(pcie_sm_sequence) / sizeof(pcie_sm_sequence[0]); i++) {
		pcie_wr(sm, PCIE_SM_BRANCH + 4 * i, pcie_sm_sequence[i]);
	}
	/* "start": the vendor writes one to the start offset once the sequence is in place */
	pcie_wr(sm, PCIE_SM_START, 1);
	delay_for_interval(20, NSEC_PER_MSEC);
	after = pcie_rd(sm, PCIE_SM_START);
	f.phy_gdscr = after;
	f.ra[0] = pcie_rd(pcie_phy, PCIE_PHY_STATUS_OFFSET);
	f.ra[1] = pcie_rd(pcie_parf, PARF_SYS_CTRL);
	f.ok = 170;
	pcie_leave_findings(&f);
	printf("pcie: 17: sm start %#x -> %#x; phy status %#x, parf %#x\n", before, after, f.ra[0], f.ra[1]);
	return true;
}


/*
 * After the subsystem manager has been started, the controller reads back zero: the SM is what
 * powers this whole block, so bringing it up leaves the controller to be initialised again, in
 * that order. This does exactly that and then looks.
 */
static bool a750_pcie_after_sm(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, phy_status;

	if (!pcie_map()) {
		return false;
	}
	printf("pcie: 17b: before the clocks: parf %#x, phy %#x\n", pcie_rd(pcie_parf, PARF_SYS_CTRL),
	    pcie_rd(pcie_phy, PCIE_PHY_STATUS_OFFSET));

	/* the controller's power domains, clocks and resets (the same as step 1) */
	value = pcie_rd(pcie_gcc, GCC_GDSC_COLLAPSE);
	pcie_wr(pcie_gcc, GCC_GDSC_COLLAPSE, value | (1u << 0) | (1u << 3));
	pcie_power_domain_on(GCC_PCIE_GDSCR);
	pcie_power_domain_on(GCC_PCIE_PHY_GDSCR);
	value = pcie_rd(pcie_gcc, GCC_CLK_CBCR1);
	pcie_wr(pcie_gcc, GCC_CLK_CBCR1, value | PCIE_CLK_VOTE1_BITS);
	value = pcie_rd(pcie_gcc, GCC_CLK_CBCR0);
	pcie_wr(pcie_gcc, GCC_CLK_CBCR0, value | (1u << 22));
	pcie_wr(pcie_gcc, GCC_PCIE_0_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_0_PHY_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_0_NOCSR_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_PHY_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_PHY_CFG_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_PHY_COM_BCR, 0);
	delay_for_interval(10, NSEC_PER_MSEC);

	phy_status = pcie_rd(pcie_phy, PCIE_PHY_STATUS_OFFSET);
	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	f.gdscr = pcie_rd(pcie_parf, PARF_SYS_CTRL);
	f.phy_gdscr = phy_status;
	f.cbcr0 = dbi != 0 ? pcie_rd(dbi, 0x0) : 0;
	f.cbcr1 = dbi != 0 ? pcie_rd(dbi, 0x80) : 0;
	f.ok = (f.gdscr != 0 || f.cbcr0 != 0) ? 171 : 172;
	pcie_leave_findings(&f);
	printf("pcie: 17b: after the clocks: parf %#x, phy %#x, dbi id %#x, link %#x\n",
	    f.gdscr, f.phy_gdscr, f.cbcr0, f.cbcr1);
	return true;
}


/* PARF registers that tell the controller where its own windows are (pcie-qcom.c). */
#define PCIE_PARF_DBI_BASE_ADDR   0x168
#define PCIE_PARF_SLV_SPACE_SIZE  0x16c
#define PCIE_SLV_ADDR_SPACE_SZ    0x80000000u

/*
 * Step 8: after the subsystem manager comes up the controller is alive again, but its DBI window
 * has been reset - the reads came back shifted, the vendor id appearing where another register
 * should be. The vendor writes the window's address back before touching the core.
 */
static bool a750_pcie_dbi_base(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value;

	if (!pcie_map()) {
		return false;
	}
	f.gdscr = pcie_rd(pcie_parf, PCIE_PARF_DBI_BASE_ADDR);
	f.phy_gdscr = pcie_rd(pcie_parf, PCIE_PARF_SLV_SPACE_SIZE);
	printf("pcie: 17c: dbi base was %#x, slave space %#x\n", f.gdscr, f.phy_gdscr);
	pcie_wr(pcie_parf, PCIE_PARF_DBI_BASE_ADDR, (uint32_t)PCIE_DBI_PHYS);
	pcie_wr(pcie_parf, PCIE_PARF_SLV_SPACE_SIZE, PCIE_SLV_ADDR_SPACE_SZ);
	delay_for_interval(5, NSEC_PER_MSEC);

	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	f.cbcr0 = dbi != 0 ? pcie_rd(dbi, 0x0) : 0;
	f.cbcr1 = dbi != 0 ? pcie_rd(dbi, 0x80) : 0;
	f.ra[0] = pcie_rd(pcie_parf, PCIE_PARF_DBI_BASE_ADDR);
	f.ra[1] = pcie_rd(pcie_parf, PCIE_PARF_SLV_SPACE_SIZE);

	/* the root complex's own idea of what it is */
	a750_pcie_rc_setup(dbi, &f);

	value = dbi != 0 ? pcie_rd(dbi, 0x0) : 0;
	f.parf_words[0] = value;
	f.parf_words[1] = dbi != 0 ? pcie_rd(dbi, 0x80) : 0;
	f.ok = (value & 0xffff) == 0x17cb ? 172 : 173;
	pcie_leave_findings(&f);
	printf("pcie: 17c: dbi base now %#x/%#x; dbi id %#x, link %#x\n", f.ra[0], f.ra[1],
	    f.parf_words[0], f.parf_words[1]);
	return true;
}


/*
 * Linux's qcom_pcie_host_init(), in its own order (drivers/pci/controller/dwc/pcie-qcom.c):
 *
 *   ops->init()      clocks, resets, power domains
 *   phy_power_on()   the device tree's whole PHY sequence
 *   ops->post_init() PHY out of its lowest state, DBI base, MHI clock
 *   (PERST released here - the port leaves that pin alone, both times it touched it the phone
 *    turned off, and the boot loader's state is what it is)
 * then dw_pcie_setup_rc(), ltssm_enable(), wait for the link.
 *
 * The earlier attempts started the link with the PHY still unprogrammed, which is the best
 * explanation for the phone dropping into its diagnostic mode each time.
 */
static bool a750_pcie_vendor_order(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, state = 0, link_status = 0, vendor = 0;
	unsigned watchdog = 0;
	bool powered, link = false;

	if (!pcie_map()) {
		return false;
	}
	/* 1. the supplies */
	powered = a750_pcie_wlan_power();
	printf("pcie: 18: supplies %s\n", powered ? "on" : "not all answered");
	delay_for_interval(20, NSEC_PER_MSEC);

	/* 2. the controller: clock, resets, domains */
	a750_pcie_step1();
	delay_for_interval(5, NSEC_PER_MSEC);

	/* 3. the PHY: the device tree's sequence */
	printf("pcie: 18: writing the PHY sequence\n");
	for (unsigned i = 0; i < sizeof(pcie_phy_sequence) / sizeof(pcie_phy_sequence[0]); i++) {
		const struct pcie_phy_triplet *t = &pcie_phy_sequence[i];

		pcie_wr(pcie_phy, t->offset, t->value);
		if (t->delay_us != 0) {
			delay_for_interval(t->delay_us, NSEC_PER_USEC);
		}
	}
	for (unsigned wait = 0; wait < 100; wait++) {
		state = pcie_rd(pcie_phy, PCIE_PHY_STATUS_OFFSET);
		if (state & (1u << PCIE_PHY_STATUS_BIT)) {
			break;
		}
		delay_for_interval(1, NSEC_PER_MSEC);
	}
	printf("pcie: 18: PHY status %#x\n", state);

	/* 4. post init */
	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);
	pcie_wr(pcie_parf, PCIE_PARF_DBI_BASE_ADDR, (uint32_t)PCIE_DBI_PHYS);
	pcie_wr(pcie_parf, PCIE_PARF_SLV_SPACE_SIZE, PCIE_SLV_ADDR_SPACE_SZ);
	delay_for_interval(5, NSEC_PER_MSEC);

	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	f.parf_words[3] = dbi != 0 ? pcie_rd(dbi, 0x0) : 0;

	/* 5. the root complex itself */
	a750_pcie_rc_setup(dbi, &f);

	/* 6. and only now the link */
	value = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	pcie_wr(pcie_parf, PCIE_PARF_LTSSM, value | PCIE_PARF_LTSSM_EN);
	printf("pcie: 18: LTSSM %#x -> %#x\n", value, pcie_rd(pcie_parf, PCIE_PARF_LTSSM));

	for (unsigned wait = 0; wait < 300 && watchdog == 0; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (dbi != 0) {
			link_status = pcie_rd(dbi, 0x80);
			if (link_status & (1u << 13)) {
				link = true;
				break;
			}
		}
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	if (link && dbi != 0) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
		}
	}
	f.ok = link ? 180 : 179;
	f.gdscr = state;
	f.phy_gdscr = link_status;
	f.parf_words[0] = vendor;
	f.parf_words[1] = dbi != 0 ? pcie_rd(dbi, 0x0) : 0;
	pcie_leave_findings(&f);
	printf("pcie: 18: LTSSM %#x, link %#x, endpoint %#x\n", state, link_status, vendor);
	return link;
}


#define PCIE_PARF_DBI_BASE_V2    0x350
#define PCIE_PARF_DBI_BASE_V2_HI 0x354
#define PCIE_PARF_SLV_V2         0x358
#define PCIE_PARF_SLV_V2_HI      0x35c
#define PCIE_ELBI_PHYS           0x60000f20UL
#define PCIE_ELBI_SIZE           0xa8UL
#define PCIE_ELBI_SYS_CTRL       0x04
#define PCIE_ELBI_SYS_STTS       0x08

static bool a750_pcie_dbi_diag(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi, elbi;
	uint32_t ltssm_before, ltssm_after;

	if (!pcie_map()) {
		return false;
	}
	f.ra[0] = pcie_rd(pcie_parf, PCIE_PARF_DBI_BASE_ADDR);
	f.ra[1] = pcie_rd(pcie_parf, PCIE_PARF_SLV_SPACE_SIZE);
	f.ra[2] = pcie_rd(pcie_parf, PCIE_PARF_DBI_BASE_V2);
	f.ra[3] = pcie_rd(pcie_parf, PCIE_PARF_DBI_BASE_V2_HI);
	f.ra[4] = pcie_rd(pcie_parf, PCIE_PARF_SLV_V2);
	f.ra[5] = pcie_rd(pcie_parf, PCIE_PARF_SLV_V2_HI);

	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	elbi = ml_io_map_unmappable(PCIE_ELBI_PHYS, PCIE_ELBI_SIZE, VM_WIMG_WCOMB);

	f.gdscr = dbi != 0 ? pcie_rd(dbi, 0x0) : 0;
	f.phy_gdscr = elbi != 0 ? pcie_rd(elbi, PCIE_ELBI_SYS_STTS) : 0;
	f.cbcr0 = elbi != 0 ? pcie_rd(elbi, PCIE_ELBI_SYS_CTRL) : 0;

	/* is the link state machine's enable bit taken at all? */
	ltssm_before = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	pcie_wr(pcie_parf, PCIE_PARF_LTSSM, ltssm_before | PCIE_PARF_LTSSM_EN);
	delay_for_interval(5, NSEC_PER_MSEC);
	ltssm_after = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);

	f.cbcr1 = ltssm_before;
	f.ok = 190;
	f.parf_words[0] = ltssm_after;
	f.parf_words[1] = f.ra[0];
	printf("pcie: 19: dbi base v1 %#x/%#x, v2 %#x/%#x slv %#x/%#x; elbi stts %#x ctrl %#x;"
	    " dbi id %#x; ltssm %#x -> %#x\n",
	    f.ra[0], f.ra[1], f.ra[2], f.ra[3], f.ra[4], f.ra[5], f.phy_gdscr, f.cbcr0, f.gdscr,
	    ltssm_before, ltssm_after);
	pcie_leave_findings(&f);
	return true;
}


/*
 * What the last diagnostic shows: the boot loader had already set PARF_LTSSM's enable bit (it read
 * 0x100), and writing it back cleared it - every attempt so far was switching the link state
 * machine *off*. Nothing here writes that register; the state is only watched.
 */
static bool a750_pcie_never_write_ltssm(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, state = 0, first = 0, link_status = 0, vendor = 0;
	bool powered, link = false;

	if (!pcie_map()) {
		return false;
	}
	powered = a750_pcie_wlan_power();
	printf("pcie: 19b: supplies %s\n", powered ? "on" : "not all answered");
	delay_for_interval(20, NSEC_PER_MSEC);

	a750_pcie_step1();
	delay_for_interval(5, NSEC_PER_MSEC);

	for (unsigned i = 0; i < sizeof(pcie_phy_sequence) / sizeof(pcie_phy_sequence[0]); i++) {
		const struct pcie_phy_triplet *t = &pcie_phy_sequence[i];

		pcie_wr(pcie_phy, t->offset, t->value);
		if (t->delay_us != 0) {
			delay_for_interval(t->delay_us, NSEC_PER_USEC);
		}
	}
	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);

	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	a750_pcie_rc_setup(dbi, &f);

	first = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	f.cbcr1 = first;
	for (unsigned wait = 0; wait < 400; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (dbi != 0) {
			link_status = pcie_rd(dbi, 0x80);
			if (link_status & (1u << 13)) {
				link = true;
				break;
			}
		}
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	if (link && dbi != 0) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
		}
	}
	f.ok = link ? 191 : 192;
	f.gdscr = state;
	f.phy_gdscr = link_status;
	f.parf_words[0] = vendor;
	f.parf_words[1] = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	printf("pcie: 19b: LTSSM was %#x, now %#x (state %#x), link %#x, endpoint %#x\n",
	    first, f.parf_words[1], state, link_status, vendor);
	pcie_leave_findings(&f);
	return link;
}


/*
 * PERST#, the vendor's way: assert (drive low), hold, then release (drive high) only after the
 * PHY and the controller are up. Both earlier attempts drove it without clearing the pin's
 * function select, which - if the pin was still muxed to the controller - means software and
 * hardware were driving the same line; the function field is cleared here first.
 */
#define PCIE_TLMM_FUNC_SEL_MASK  0x3cu

static bool a750_pcie_perst_sequence(void)
{
	struct pcie_findings f = { 0 };
	uint32_t cfg, before;

	if (pcie_tlmm == 0) {
		pcie_tlmm = ml_io_map_unmappable(PCIE_TLMM_PHYS, PCIE_TLMM_SIZE, VM_WIMG_IO);
	}
	if (pcie_tlmm == 0) {
		return false;
	}
	before = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_CFG);
	f.gdscr = before;

	cfg = (before & ~PCIE_TLMM_FUNC_SEL_MASK) | PCIE_TLMM_CFG_OE;   /* function 0, output */
	pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_CFG, cfg);
	delay_for_interval(5, NSEC_PER_MSEC);

	/* assert: the endpoint is held in reset while its supplies settle */
	pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF, 0);
	delay_for_interval(10, NSEC_PER_MSEC);
	/* release */
	pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF, 1);
	delay_for_interval(100, NSEC_PER_MSEC);

	f.phy_gdscr = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF);
	f.cbcr0 = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_CFG);
	f.ra[0] = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	f.ra[1] = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
	f.ok = 200;
	pcie_leave_findings(&f);
	printf("pcie: 20: perst: cfg %#x -> %#x, out %u; ltssm %#x (state %#x)\n", before, f.cbcr0,
	    f.phy_gdscr, f.ra[0], f.ra[1]);
	return true;
}


/* The smallest useful step: the rails, with the device tree's own voltages, and the result
 * written before anything else is touched. */
static bool a750_pcie_rails_only(void)
{
	struct pcie_findings f = { 0 };
	bool ok = false;

	if (!pcie_map()) {
		f.ok = 221;
		pcie_leave_findings(&f);
		return false;
	}
	ok = a750_pcie_wlan_power();
	f.ok = ok ? 220 : 222;
	f.gdscr = pcie_rsc_state.irq_enable_readback;
	pcie_leave_findings(&f);
	printf("pcie: 22: the rails: %s\n", ok ? "all answered" : "not all answered");
	return ok;
}


/*
 * One rail at a time, and the shared page is written *before* the rail is touched: if the phone
 * goes down, the page still says which rail it was on. pcrail=N picks the rail (1..6).
 */
static bool a750_pcie_one_rail(uint32_t wanted)
{
	struct pcie_findings f = { 0 };
	struct pcie_rail rail = { 0 };
	uint32_t addresses[4] = { 0 }, values[4] = { 0 };
	const struct pcie_reg_request *entry;
	bool ok;

	/* the rail number comes in the boot argument itself: pcie=231 is the first rail */
	if (wanted < 1 || wanted > sizeof(pcie_wlan_regs) / sizeof(pcie_wlan_regs[0])) {
		wanted = 1;
	}
	entry = &pcie_wlan_regs[wanted - 1];

	/* the marker first */
	f.ok = 230;
	f.gdscr = wanted;
	f.phy_gdscr = entry->voltage_mv;
	pcie_leave_findings(&f);

	if (!pcie_map() || !a750_pcie_rsc_init() || !pcie_look_up(entry->name, &rail) ||
	    rail.address == 0) {
		f.ok = 232;
		pcie_leave_findings(&f);
		return false;
	}
	addresses[0] = rail.address + PCIE_VREG_VOLTAGE; values[0] = entry->voltage_mv;
	addresses[1] = rail.address + PCIE_VREG_MODE;    values[1] = PCIE_PMIC5_LDO_HPM;
	addresses[2] = rail.address + PCIE_VREG_ENABLE;  values[2] = 1;
	ok = pcie_rpmh_write(addresses, values, 3);

	f.ok = ok ? 231 : 233;
	f.gdscr = wanted;
	f.phy_gdscr = entry->voltage_mv;
	f.cbcr0 = ok ? 1 : 0;
	pcie_leave_findings(&f);
	printf("pcie: 23: rail %u (%s, %u mV): %s\n", wanted, entry->name, entry->voltage_mv,
	    ok ? "answered" : "no answer");
	return ok;
}


/*
 * The supplies, in the order and the pace that the single-rail runs proved safe: the three LDOs
 * first, then each of the endpoint's six rails on its own with a short pause between, instead of
 * twenty-seven commands at once.
 */
static bool a750_pcie_staged_power(void)
{
	for (unsigned r = 0; r < sizeof(pcie_wlan_regs) / sizeof(pcie_wlan_regs[0]); r++) {
		struct pcie_rail rail = { 0 };
		uint32_t addresses[4] = { 0 }, values[4] = { 0 };
		bool ok;

		if (!pcie_look_up(pcie_wlan_regs[r].name, &rail) || rail.address == 0) {
			continue;
		}
		addresses[0] = rail.address + PCIE_VREG_VOLTAGE; values[0] = pcie_wlan_regs[r].voltage_mv;
		addresses[1] = rail.address + PCIE_VREG_MODE;    values[1] = PCIE_PMIC5_LDO_HPM;
		addresses[2] = rail.address + PCIE_VREG_ENABLE;  values[2] = 1;
		ok = pcie_rpmh_write(addresses, values, 3);
		printf("pcie: 24: %s (%u mV): %s\n", pcie_wlan_regs[r].name, pcie_wlan_regs[r].voltage_mv,
		    ok ? "on" : "no answer");
		if (!ok) {
			return false;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	return true;
}

static bool a750_pcie_staged_bring_up(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, state = 0, first = 0, link_status = 0, vendor = 0;
	bool powered, link = false;

	if (!pcie_map()) {
		return false;
	}
	f.ok = 240;
	pcie_leave_findings(&f);                /* the marker: if it goes down, it was the power */

	powered = a750_pcie_staged_power();
	printf("pcie: 24: supplies %s\n", powered ? "all on" : "not all");
	delay_for_interval(50, NSEC_PER_MSEC);

	a750_pcie_step1();
	delay_for_interval(5, NSEC_PER_MSEC);

	for (unsigned i = 0; i < sizeof(pcie_phy_sequence) / sizeof(pcie_phy_sequence[0]); i++) {
		const struct pcie_phy_triplet *t = &pcie_phy_sequence[i];

		pcie_wr(pcie_phy, t->offset, t->value);
		if (t->delay_us != 0) {
			delay_for_interval(t->delay_us, NSEC_PER_USEC);
		}
	}
	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);

	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	a750_pcie_rc_setup(dbi, &f);

	first = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	for (unsigned wait = 0; wait < 400; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (dbi != 0) {
			link_status = pcie_rd(dbi, 0x80);
			if (link_status & (1u << 13)) {
				link = true;
				break;
			}
		}
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	if (link && dbi != 0) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
		}
	}
	f.ok = link ? 241 : 242;
	f.gdscr = state;
	f.phy_gdscr = link_status;
	f.cbcr1 = first;
	f.parf_words[0] = vendor;
	pcie_leave_findings(&f);
	printf("pcie: 24: LTSSM %#x -> state %#x, link %#x, endpoint %#x\n", first, state, link_status,
	    vendor);
	return link;
}


/*
 * The same bring-up, with PERST# finally driven the vendor's way - assert low, hold, release -
 * but only after the supplies are in place, and with the shared page saying which step it is on,
 * because every earlier attempt to touch that pin took the phone down.
 */
static bool a750_pcie_with_perst(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, state = 0, first = 0, link_status = 0, vendor = 0, cfg;
	bool link = false;

	if (!pcie_map()) {
		return false;
	}
	f.ok = 250;                     /* powering */
	pcie_leave_findings(&f);
	if (!a750_pcie_staged_power()) {
		f.ok = 259;
		pcie_leave_findings(&f);
		return false;
	}
	delay_for_interval(50, NSEC_PER_MSEC);

	/* PERST: assert, hold, release */
	f.ok = 251;                     /* about to drive the pin */
	pcie_leave_findings(&f);
	if (pcie_tlmm == 0) {
		pcie_tlmm = ml_io_map_unmappable(PCIE_TLMM_PHYS, PCIE_TLMM_SIZE, VM_WIMG_IO);
	}
	if (pcie_tlmm != 0) {
		cfg = (pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_CFG) & ~0x3cu) |
		      PCIE_TLMM_CFG_OE;
		pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_CFG, cfg);
		delay_for_interval(5, NSEC_PER_MSEC);
		f.ok = 252;             /* cfg written */
		pcie_leave_findings(&f);
		pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF, 0);
		delay_for_interval(10, NSEC_PER_MSEC);
		f.ok = 253;             /* asserted */
		pcie_leave_findings(&f);
		pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF, 1);
		delay_for_interval(100, NSEC_PER_MSEC);
		f.ok = 254;             /* released */
		pcie_leave_findings(&f);
	}

	/* the PHY, the root complex, and then only watch */
	a750_pcie_step1();
	delay_for_interval(5, NSEC_PER_MSEC);
	for (unsigned i = 0; i < sizeof(pcie_phy_sequence) / sizeof(pcie_phy_sequence[0]); i++) {
		const struct pcie_phy_triplet *t = &pcie_phy_sequence[i];

		pcie_wr(pcie_phy, t->offset, t->value);
		if (t->delay_us != 0) {
			delay_for_interval(t->delay_us, NSEC_PER_USEC);
		}
	}
	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);
	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	a750_pcie_rc_setup(dbi, &f);

	first = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	for (unsigned wait = 0; wait < 400; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (dbi != 0) {
			link_status = pcie_rd(dbi, 0x80);
			if (link_status & (1u << 13)) {
				link = true;
				break;
			}
		}
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	if (link && dbi != 0) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
		}
	}
	f.ok = link ? 255 : 256;
	f.gdscr = state;
	f.phy_gdscr = link_status;
	f.cbcr1 = first;
	f.parf_words[0] = vendor;
	pcie_leave_findings(&f);
	printf("pcie: 25: LTSSM %#x -> state %#x, link %#x, endpoint %#x\n", first, state, link_status,
	    vendor);
	return link;
}


/* dt: qcom,pcie-sm-branch-seq, and the two override registers from pcie_sm_regs */
static const uint32_t pcie_sm_branch_sequence[] = { 0x04, 0x1c, 0x24, 0x2c, 0x00, 0x00, 0x00 };
#define PCIE_SM_PWR_CTRL   0x1040
#define PCIE_SM_PWR_MASK   0x1048

/*
 * Linux's msm_pcie_cesta_load_sm_seq(): clear the power-control overrides, load the main sequence
 * at offset zero (not at the branch offset - that was the port's mistake, and it left the state
 * manager unable to bring its instance up), load the branch sequence at its own offset, then
 * start it.
 */
static bool a750_pcie_sm_correct(void)
{
	vm_offset_t sm;
	uint32_t start;

	sm = ml_io_map_unmappable(PCIE_SM_PHYS, PCIE_SM_SIZE, VM_WIMG_WCOMB);
	if (sm == 0) {
		printf("pcie: 26: the state manager cannot be mapped\n");
		return false;
	}
	pcie_wr(sm, PCIE_SM_PWR_CTRL, 0);
	pcie_wr(sm, PCIE_SM_PWR_MASK, 0);
	for (unsigned i = 0; i < sizeof(pcie_sm_sequence) / sizeof(pcie_sm_sequence[0]); i++) {
		pcie_wr(sm, 4 * i, pcie_sm_sequence[i]);
	}
	for (unsigned i = 0; i < sizeof(pcie_sm_branch_sequence) / sizeof(pcie_sm_branch_sequence[0]); i++) {
		pcie_wr(sm, PCIE_SM_BRANCH + 4 * i, pcie_sm_branch_sequence[i]);
	}
	start = pcie_rd(sm, PCIE_SM_START);
	pcie_wr(sm, PCIE_SM_START, start | 1u);
	delay_for_interval(20, NSEC_PER_MSEC);
	printf("pcie: 26: state manager loaded (start %#x -> %#x)\n", start, pcie_rd(sm, PCIE_SM_START));
	return true;
}

static bool a750_pcie_sm_bring_up(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, state = 0, first = 0, link_status = 0, vendor = 0;
	bool link = false;

	if (!pcie_map()) {
		return false;
	}
	f.ok = 260;
	pcie_leave_findings(&f);

	if (!a750_pcie_staged_power()) {
		f.ok = 269;
		pcie_leave_findings(&f);
		return false;
	}
	delay_for_interval(20, NSEC_PER_MSEC);

	a750_pcie_sm_correct();
	delay_for_interval(20, NSEC_PER_MSEC);

	a750_pcie_step1();
	delay_for_interval(5, NSEC_PER_MSEC);

	for (unsigned i = 0; i < sizeof(pcie_phy_sequence) / sizeof(pcie_phy_sequence[0]); i++) {
		const struct pcie_phy_triplet *t = &pcie_phy_sequence[i];

		pcie_wr(pcie_phy, t->offset, t->value);
		if (t->delay_us != 0) {
			delay_for_interval(t->delay_us, NSEC_PER_USEC);
		}
	}
	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);

	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	a750_pcie_rc_setup(dbi, &f);

	first = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	for (unsigned wait = 0; wait < 500; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (dbi != 0) {
			link_status = pcie_rd(dbi, 0x80);
			if (link_status & (1u << 13)) {
				link = true;
				break;
			}
		}
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	if (link && dbi != 0) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
		}
	}
	f.ok = link ? 265 : 266;
	f.gdscr = state;
	f.phy_gdscr = link_status;
	f.cbcr1 = first;
	f.parf_words[0] = vendor;
	pcie_leave_findings(&f);
	printf("pcie: 26: LTSSM %#x -> state %#x, link %#x, endpoint %#x\n", first, state, link_status,
	    vendor);
	return link;
}


/* The registers msm_pcie_enable_link() writes, with the vendor's own offsets (pci-msm.c). */
#define PCIE_PARF_DEVICE_TYPE     0x1000
#define PCIE_PARF_PM_CTRL         0x20
#define PCIE_PARF_MHI_CLK_RST     0x174
#define PCIE_PARF_INT_ALL_MASK    0x22c
#define PCIE_PARF_CFG_BITS_3      0x2c4
#define PCIE_PARF_DBI_BASE        0x350
#define PCIE_PARF_SLV_SPACE       0x358
#define PCIE_PARF_AXI_HALT        0x1a8
#define PCIE_DBI_LANE_SKEW_OFF    0x714
#define PCIE_SLV_SPACE_DEFAULT    0x4000000u

/*
 * msm_pcie_enable_link(), minus the pin: the PARF configuration first (device type, the window
 * addresses, the system control word the vendor writes), then the PHY, then a wait of the
 * device tree's ep latency, then the link is watched.
 */
static bool a750_pcie_vendor_link(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, state = 0, link_status = 0, vendor = 0, ltssm0;
	bool link = false;

	if (!pcie_map()) {
		return false;
	}
	f.ok = 270;
	pcie_leave_findings(&f);

	if (!a750_pcie_staged_power()) {
		f.ok = 279;
		pcie_leave_findings(&f);
		return false;
	}
	delay_for_interval(20, NSEC_PER_MSEC);
	a750_pcie_step1();
	delay_for_interval(5, NSEC_PER_MSEC);

	/* 1. root complex mode */
	pcie_wr(pcie_parf, PCIE_PARF_DEVICE_TYPE, 4);
	/* 2. L1: clear REQ_NOT_ENTR_L1 */
	value = pcie_rd(pcie_parf, PCIE_PARF_PM_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PM_CTRL, value & ~(1u << 5));
	/* 3. the PHY out of its lowest power state */
	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);
	/* 4. the window addresses (the vendor writes zero for the DBI base) */
	pcie_wr(pcie_parf, PCIE_PARF_DBI_BASE, 0);
	pcie_wr(pcie_parf, PCIE_PARF_SLV_SPACE, PCIE_SLV_SPACE_DEFAULT);
	/* 5. the system control word from msm_pcie_enable_link() */
	pcie_wr(pcie_parf, PARF_SYS_CTRL, 0x365e);
	/* 6. MHI clock reset control, bit 4 */
	value = pcie_rd(pcie_parf, PCIE_PARF_MHI_CLK_RST);
	pcie_wr(pcie_parf, PCIE_PARF_MHI_CLK_RST, value | (1u << 4));
	/* 7. interrupt mask: zero, then the bits the vendor enables */
	pcie_wr(pcie_parf, PCIE_PARF_INT_ALL_MASK, 0);
	pcie_wr(pcie_parf, PCIE_PARF_INT_ALL_MASK, 0x7f80d202u);
	/* 8. the AXI master write halt window */
	value = pcie_rd(pcie_parf, PCIE_PARF_AXI_HALT);
	pcie_wr(pcie_parf, PCIE_PARF_AXI_HALT, (1u << 31) | value);

	printf("pcie: 27: parf now: type %#x, sys ctrl %#x, dbi base %#x/%#x, int mask %#x\n",
	    pcie_rd(pcie_parf, PCIE_PARF_DEVICE_TYPE), pcie_rd(pcie_parf, PARF_SYS_CTRL),
	    pcie_rd(pcie_parf, PCIE_PARF_DBI_BASE), pcie_rd(pcie_parf, PCIE_PARF_SLV_SPACE),
	    pcie_rd(pcie_parf, PCIE_PARF_INT_ALL_MASK));

	/* 9. the PHY sequence */
	for (unsigned i = 0; i < sizeof(pcie_phy_sequence) / sizeof(pcie_phy_sequence[0]); i++) {
		const struct pcie_phy_triplet *t = &pcie_phy_sequence[i];

		pcie_wr(pcie_phy, t->offset, t->value);
		if (t->delay_us != 0) {
			delay_for_interval(t->delay_us, NSEC_PER_USEC);
		}
	}
	/* 10. cfg bits 3 and the lane skew register */
	value = pcie_rd(pcie_parf, PCIE_PARF_CFG_BITS_3);
	pcie_wr(pcie_parf, PCIE_PARF_CFG_BITS_3, (value & ~1u) | (1u << 8));
	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	if (dbi != 0) {
		value = pcie_rd(dbi, PCIE_DBI_LANE_SKEW_OFF);
		pcie_wr(dbi, PCIE_DBI_LANE_SKEW_OFF, value | (1u << 5));
	}
	/* 11. the endpoint's latency before the link is expected */
	delay_for_interval(10, NSEC_PER_MSEC);

	ltssm0 = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	for (unsigned wait = 0; wait < 500; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (dbi != 0) {
			link_status = pcie_rd(dbi, 0x80);
			if (link_status & (1u << 13)) {
				link = true;
				break;
			}
		}
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	if (link && dbi != 0) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
		}
	}
	f.ok = link ? 275 : 276;
	f.gdscr = state;
	f.phy_gdscr = link_status;
	f.cbcr1 = ltssm0;
	f.parf_words[0] = vendor;
	pcie_leave_findings(&f);
	printf("pcie: 27: ltssm %#x, state %#x, link %#x, endpoint %#x\n", ltssm0, state, link_status,
	    vendor);
	return link;
}


/*
 * The whole vendor sequence with the pin at last, and a marker in the shared page before each
 * step: the supplies (280), the PARF configuration (281), the PHY (282), asserting PERST (283),
 * releasing it (284), and the link (285).
 */
static bool a750_pcie_full_with_perst(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, state = 0, link_status = 0, vendor = 0, cfg;
	bool link = false;

	if (!pcie_map()) {
		return false;
	}
	f.ok = 280; pcie_leave_findings(&f);
	if (!a750_pcie_staged_power()) {
		f.ok = 289; pcie_leave_findings(&f); return false;
	}
	delay_for_interval(20, NSEC_PER_MSEC);
	a750_pcie_step1();
	delay_for_interval(5, NSEC_PER_MSEC);

	f.ok = 281; pcie_leave_findings(&f);
	pcie_wr(pcie_parf, PCIE_PARF_DEVICE_TYPE, 4);
	value = pcie_rd(pcie_parf, PCIE_PARF_PM_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PM_CTRL, value & ~(1u << 5));
	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);
	pcie_wr(pcie_parf, PCIE_PARF_DBI_BASE, 0);
	pcie_wr(pcie_parf, PCIE_PARF_SLV_SPACE, PCIE_SLV_SPACE_DEFAULT);
	pcie_wr(pcie_parf, PARF_SYS_CTRL, 0x365e);
	value = pcie_rd(pcie_parf, PCIE_PARF_MHI_CLK_RST);
	pcie_wr(pcie_parf, PCIE_PARF_MHI_CLK_RST, value | (1u << 4));
	pcie_wr(pcie_parf, PCIE_PARF_INT_ALL_MASK, 0);
	pcie_wr(pcie_parf, PCIE_PARF_INT_ALL_MASK, 0x7f80d202u);
	value = pcie_rd(pcie_parf, PCIE_PARF_AXI_HALT);
	pcie_wr(pcie_parf, PCIE_PARF_AXI_HALT, (1u << 31) | value);

	f.ok = 282; pcie_leave_findings(&f);
	for (unsigned i = 0; i < sizeof(pcie_phy_sequence) / sizeof(pcie_phy_sequence[0]); i++) {
		const struct pcie_phy_triplet *t = &pcie_phy_sequence[i];

		pcie_wr(pcie_phy, t->offset, t->value);
		if (t->delay_us != 0) {
			delay_for_interval(t->delay_us, NSEC_PER_USEC);
		}
	}
	value = pcie_rd(pcie_parf, PCIE_PARF_CFG_BITS_3);
	pcie_wr(pcie_parf, PCIE_PARF_CFG_BITS_3, (value & ~1u) | (1u << 8));
	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	if (dbi != 0) {
		value = pcie_rd(dbi, PCIE_DBI_LANE_SKEW_OFF);
		pcie_wr(dbi, PCIE_DBI_LANE_SKEW_OFF, value | (1u << 5));
	}

	/* the pin */
	f.ok = 283; pcie_leave_findings(&f);
	if (pcie_tlmm == 0) {
		pcie_tlmm = ml_io_map_unmappable(PCIE_TLMM_PHYS, PCIE_TLMM_SIZE, VM_WIMG_IO);
	}
	if (pcie_tlmm != 0) {
		cfg = (pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_CFG) & ~0x3cu) |
		      PCIE_TLMM_CFG_OE;
		pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_CFG, cfg);
		delay_for_interval(2, NSEC_PER_MSEC);
		pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF, 0);
		delay_for_interval(10, NSEC_PER_MSEC);
		f.ok = 284; pcie_leave_findings(&f);
		pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF, 1);
		delay_for_interval(10, NSEC_PER_MSEC);
	}

	f.ok = 285; pcie_leave_findings(&f);
	for (unsigned wait = 0; wait < 500; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (dbi != 0) {
			link_status = pcie_rd(dbi, 0x80);
			if (link_status & (1u << 13)) {
				link = true;
				break;
			}
		}
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	if (link && dbi != 0) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
		}
	}
	f.ok = link ? 286 : 287;
	f.gdscr = state;
	f.phy_gdscr = link_status;
	f.parf_words[0] = vendor;
	pcie_leave_findings(&f);
	printf("pcie: 28: state %#x, link %#x, endpoint %#x\n", state, link_status, vendor);
	return link;
}


#define PCIE_DUMP_OFFSET 0x400
#define PCIE_DUMP_MAX    200

struct pcie_dump_entry {
	char name[8];
	uint32_t address;
};

/* Read only: every resource the boot loader's database holds, so a rail that was missed can be
 * found by name instead of guessed (vdd-wlan-io is on a PMIC whose letter the port never knew). */
static bool a750_pcie_cmddb_dump(void)
{
	static struct pcie_dump_entry entries[PCIE_DUMP_MAX];
	vm_offset_t page = pcie_shared_page();
	unsigned found = 0;

	if (page == 0) {
		return false;
	}
	if (pcie_cmd_db == NULL) {
		pcie_cmd_db = (const struct pcie_cmd_db_header *)ml_io_map_unmappable(PCIE_CMD_DB_PHYS,
		    PCIE_CMD_DB_SIZE, VM_WIMG_WCOMB);
	}
	if (pcie_cmd_db == NULL) {
		return false;
	}
	for (unsigned s = 0; s < 8 && found < PCIE_DUMP_MAX; s++) {
		const struct pcie_cmd_db_slave *slave = &pcie_cmd_db->slave[s];
		const struct pcie_cmd_db_entry *entry;

		if (slave->id == 0 || slave->count > 512) {
			continue;
		}
		entry = (const struct pcie_cmd_db_entry *)(pcie_cmd_db->data + slave->header_offset);
		for (unsigned i = 0; i < slave->count && found < PCIE_DUMP_MAX; i++) {
			memcpy(entries[found].name, entry[i].id, 8);
			entries[found].address = entry[i].address;
			found++;
		}
	}
	memcpy((void *)(page + PCIE_DUMP_OFFSET), &found, 4);
	memcpy((void *)(page + PCIE_DUMP_OFFSET + 4), entries, sizeof(entries[0]) * found);
	printf("pcie: 30: %u resources listed\n", found);
	return true;
}


/*
 * The order UniXNU's WifiProbe.cpp uses on the same chip, which is the part the port had wrong:
 *
 *   rails on -> PERST# held low -> CLKREQ to its PCIe function
 *   -> WLAN_EN (gpio 80) low for 150 ms, then high, then 60 ms for the chip to come up
 *   -> the two GDSCs (their collapse bits CLEARED, not set - the port had it backwards)
 *   -> clocks, resets, the PARF setup, the PHY
 *   -> and only then PERST# released.
 */
/* UniXNU-OnePlus-Ace5, hardware/sm8650-wifi-pdc-routing.json: cnss_get_pinctrl() walks
 * mpm_wake_set_gpios = <18 19> and sets GPIO_INTR_CFG bit 7 on each, forwarding the two wake pins to
 * the PDC. Without it the endpoint never wakes and the link sits in Detect.Quiet; with it the link
 * reached L0 on the first poll and the WCN7850 enumerated as 17cb:1107. */
#define PCIE_PDC_WAKE_18        0x12008         /* 0x0f112008: pin 18's interrupt config */
#define PCIE_PDC_WAKE_19        0x13008         /* 0x0f113008: pin 19's */
#define PCIE_PDC_WAKE_ENABLE    (1u << 7)
#define PCIE_WLAN_EN_GPIO   80
#define PCIE_CLKREQ_GPIO    95
#define PCIE_TLMM_PULL_DOWN 1u

static void
a750_pcie_set_pin(uint32_t gpio, uint32_t cfg, int level)
{
	if (pcie_tlmm == 0) {
		pcie_tlmm = ml_io_map_unmappable(PCIE_TLMM_PHYS, PCIE_TLMM_SIZE, VM_WIMG_IO);
	}
	if (pcie_tlmm == 0) {
		return;
	}
	pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(gpio) + PCIE_TLMM_CFG, cfg);
	__asm__ volatile("dsb sy" ::: "memory");
	if (level >= 0) {
		pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(gpio) + PCIE_TLMM_OUT, (uint32_t)level);
		__asm__ volatile("dsb sy" ::: "memory");
	}
}

static bool a750_pcie_unixnu_order(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, state = 0, link_status = 0, vendor = 0, gdsc, phy_gdsc;
	unsigned tries;
	bool link = false;

	if (!pcie_map()) {
		return false;
	}
	f.ok = 320; pcie_leave_findings(&f);

	/* 1. the rails */
	if (!a750_pcie_staged_power()) {
		f.ok = 329; pcie_leave_findings(&f); return false;
	}
	delay_for_interval(20, NSEC_PER_MSEC);

	/* 2. PERST# low, and CLKREQ to its PCIe function */
	f.ok = 321; pcie_leave_findings(&f);
	a750_pcie_set_pin(PCIE_PERST_GPIO, PCIE_TLMM_PULL_DOWN | PCIE_TLMM_CFG_OE, 0);
	a750_pcie_set_pin(PCIE_CLKREQ_GPIO, 3u | (1u << 2), -1);

	/* 3. WLAN_EN: low first so the chip starts from nothing, then high */
	f.ok = 322; pcie_leave_findings(&f);
	a750_pcie_set_pin(PCIE_WLAN_EN_GPIO, PCIE_TLMM_PULL_DOWN | (3u << 6) | PCIE_TLMM_CFG_OE, 0);
	delay_for_interval(150, NSEC_PER_MSEC);
	f.ok = 323; pcie_leave_findings(&f);
	a750_pcie_set_pin(PCIE_WLAN_EN_GPIO, PCIE_TLMM_PULL_DOWN | (3u << 6) | PCIE_TLMM_CFG_OE, 1);
	delay_for_interval(60, NSEC_PER_MSEC);

	/* 4. the two power domains: their collapse bits cleared */
	f.ok = 324; pcie_leave_findings(&f);
	value = pcie_rd(pcie_gcc, GCC_GDSC_COLLAPSE);
	pcie_wr(pcie_gcc, GCC_GDSC_COLLAPSE, value & ~((1u << 0) | (1u << 3)));
	gdsc = phy_gdsc = 0;
	for (tries = 0; tries < 100; tries++) {
		gdsc = pcie_rd(pcie_gcc, GCC_PCIE_GDSCR);
		phy_gdsc = pcie_rd(pcie_gcc, GCC_PCIE_PHY_GDSCR);
		if ((gdsc & (1u << 31)) && (phy_gdsc & (1u << 31))) {
			break;
		}
		delay_for_interval(1, NSEC_PER_MSEC);
	}
	f.gdscr = gdsc;
	f.phy_gdscr = phy_gdsc;
	printf("pcie: 32: collapse %#x -> %#x; gdscr %#x/%#x\n", value,
	    pcie_rd(pcie_gcc, GCC_GDSC_COLLAPSE), gdsc, phy_gdsc);

	/* 5. clocks and resets */
	f.ok = 325; pcie_leave_findings(&f);
	value = pcie_rd(pcie_gcc, GCC_CLK_CBCR1);
	pcie_wr(pcie_gcc, GCC_CLK_CBCR1, value | 0x7fu);
	value = pcie_rd(pcie_gcc, GCC_CLK_CBCR0);
	pcie_wr(pcie_gcc, GCC_CLK_CBCR0, value | (1u << 22));
	pcie_wr(pcie_gcc, GCC_PCIE_0_BCR, 1);
	pcie_wr(pcie_gcc, GCC_PCIE_0_PHY_BCR, 1);
	delay_for_interval(1, NSEC_PER_MSEC);
	pcie_wr(pcie_gcc, GCC_PCIE_0_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_0_PHY_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_0_NOCSR_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_PHY_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_PHY_CFG_BCR, 0);
	pcie_wr(pcie_gcc, GCC_PCIE_PHY_COM_BCR, 0);
	delay_for_interval(2, NSEC_PER_MSEC);

	/* 6. the PARF setup, as qcom_pcie_init_2_7_0 does it */
	f.ok = 326; pcie_leave_findings(&f);
	pcie_wr(pcie_parf, PCIE_PARF_DEVICE_TYPE, 4);
	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);
	pcie_wr(pcie_parf, PCIE_PARF_DBI_BASE, (uint32_t)PCIE_DBI_PHYS);
	pcie_wr(pcie_parf, PCIE_PARF_SLV_SPACE, 0);
	pcie_wr(pcie_parf, PARF_SYS_CTRL, pcie_rd(pcie_parf, PARF_SYS_CTRL) & ~(1u << 29));

	/* 7. the PHY */
	f.ok = 327; pcie_leave_findings(&f);
	for (unsigned i = 0; i < sizeof(pcie_phy_sequence) / sizeof(pcie_phy_sequence[0]); i++) {
		const struct pcie_phy_triplet *t = &pcie_phy_sequence[i];

		pcie_wr(pcie_phy, t->offset, t->value);
		if (t->delay_us != 0) {
			delay_for_interval(t->delay_us, NSEC_PER_USEC);
		}
	}
	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	a750_pcie_rc_setup(dbi, &f);

	/* 8. now the reset is released */
	f.ok = 328; pcie_leave_findings(&f);
	value = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF);
	pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF, 1);
	delay_for_interval(10, NSEC_PER_MSEC);

	for (unsigned wait = 0; wait < 500; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (dbi != 0) {
			link_status = pcie_rd(dbi, 0x80);
			if (link_status & (1u << 13)) {
				link = true;
				break;
			}
		}
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	if (link && dbi != 0) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
		}
	}
	f.ok = link ? 333 : 334;
	f.gdscr = state;
	f.phy_gdscr = link_status;
	f.parf_words[0] = vendor;
	pcie_leave_findings(&f);
	printf("pcie: 32: perst was %u; state %#x, link %#x, endpoint %#x\n", value, state, link_status,
	    vendor);
	return link;
}


/*
 * What Android's pinctrl says about this board:
 *
 *   pin 94 (PERST)  claimed by 1c00000.qcom,pcie, function gpio      <- ours to drive
 *   pin 95 (CLKREQ) function pcie0_clk_req_n (a dedicated PCIe function, not gpio)
 *   pin 96 (WAKE)   function gpio
 *   pin 80 (WLAN_EN) UNCLAIMED: Android never drives it (the PDC hardware does the enabling)
 *
 * The port drove 95 as a gpio and 80 as an enable, both of which is wrong here - and driving the
 * clock-request line of a controller that is being brought up is a good way to take the phone
 * down. Only PERST# is touched now.
 */
static bool a750_pcie_perst_only(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, state = 0, link_status = 0, vendor = 0, before, elbi = 0;
	bool link = false;

	if (!pcie_map()) {
		return false;
	}
	f.ok = 330; pcie_leave_findings(&f);

	/* the two MPM wake pins, forwarded to the PDC before anything is powered: this is the step
	 * whose absence left the endpoint asleep (Detect.Quiet) in every earlier attempt */
	if (pcie_tlmm == 0) {
		pcie_tlmm = ml_io_map_unmappable(PCIE_TLMM_PHYS, PCIE_TLMM_SIZE, VM_WIMG_IO);
	}
	if (pcie_tlmm != 0) {
		uint32_t wake18 = pcie_rd(pcie_tlmm, PCIE_PDC_WAKE_18);
		uint32_t wake19 = pcie_rd(pcie_tlmm, PCIE_PDC_WAKE_19);

		/* read only: the reference writes these from UEFI and only checks them here, and a write
		 * from this kernel took the phone down - so the values are recorded and nothing else. */
		f.cbcr0 = wake18;
		f.cbcr1 = wake19;
		f.ok = 331; pcie_leave_findings(&f);
		printf("pcie: pdc wake 18=%#x 19=%#x (bit7 = forwarded to the PDC)\n", wake18, wake19);
	}

	if (!a750_pcie_staged_power()) {
		f.ok = 339; pcie_leave_findings(&f); return false;
	}
	/* the reference clock, before the controller and the PHY are addressed */
	{
		vm_offset_t refclk = ml_io_map_unmappable(PCIE_TCSR_CLKREF_PHYS, 0x1000, VM_WIMG_IO);

		if (refclk != 0) {
			uint32_t rc = pcie_rd(refclk, PCIE_TCSR_CLKREF_EN);

			pcie_wr(refclk, PCIE_TCSR_CLKREF_EN, rc | 1u);
			f.cbcr1 = pcie_rd(refclk, PCIE_TCSR_CLKREF_EN);
			f.ok = 332; pcie_leave_findings(&f);
			printf("pcie: tcsr clkref %#x -> %#x\n", rc, f.cbcr1);
		}
	}

	/* phy_rchng: 19.2 MHz selected, then the RCG update handshake */
	{
		uint32_t rchng = pcie_rd(pcie_gcc, GCC_PCIE_0_RCHNG_RCG);

		if ((rchng & 0x371fu) == 1u && !(rchng & (1u << 20))) {
			uint32_t cmd = pcie_rd(pcie_gcc, GCC_PCIE_0_RCHNG_CMD);

			if (!(cmd & 1u)) {
				pcie_wr(pcie_gcc, GCC_PCIE_0_RCHNG_RCG, rchng | (1u << 20));
				if (pcie_rd(pcie_gcc, GCC_PCIE_0_RCHNG_RCG) == (rchng | (1u << 20))) {
					pcie_wr(pcie_gcc, GCC_PCIE_0_RCHNG_CMD, cmd | 1u);
					for (unsigned k = 0; k < 500; k++) {
						if (!(pcie_rd(pcie_gcc, GCC_PCIE_0_RCHNG_CMD) & 1u)) {
							break;
						}
						delay_for_interval(1, NSEC_PER_MSEC);
					}
				}
			}
		}
		f.cbcr0 = rchng;
		f.cbcr1 = pcie_rd(pcie_gcc, GCC_PCIE_0_RCHNG_RCG);
		printf("pcie: rchng %#x -> %#x\n", rchng, f.cbcr1);
	}
	/* The pipe clock mux is left alone: writing 0x6b070 while the clock is live took the phone
	 * down (the reference implementation only parks it on TCXO before the PHY exists). */
	delay_for_interval(20, NSEC_PER_MSEC);

	/* PERST# held low, as the vendor driver does before anything else */
	f.ok = 331; pcie_leave_findings(&f);
	a750_pcie_set_pin(PCIE_PERST_GPIO, PCIE_TLMM_PULL_DOWN | PCIE_TLMM_CFG_OE, 0);

	/* the state manager is taken over before the resets, as the vendor driver does */
	if (!a750_pcie_cesta_take()) {
		printf("pcie: cesta: takeover failed (continuing)\n");
	}

	/* the controller: clocks, resets, PARF, PHY (nothing else is touched) */
	a750_pcie_step1();
	delay_for_interval(5, NSEC_PER_MSEC);
	pcie_wr(pcie_parf, PCIE_PARF_DEVICE_TYPE, 4);
	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);
	pcie_wr(pcie_parf, PCIE_PARF_DBI_BASE, (uint32_t)PCIE_DBI_PHYS);
	pcie_wr(pcie_parf, PCIE_PARF_SLV_SPACE, 0);
	pcie_wr(pcie_parf, PARF_SYS_CTRL, pcie_rd(pcie_parf, PARF_SYS_CTRL) & ~(1u << 29));

	f.ok = 332; pcie_leave_findings(&f);
	for (unsigned i = 0; i < sizeof(pcie_phy_sequence) / sizeof(pcie_phy_sequence[0]); i++) {
		const struct pcie_phy_triplet *t = &pcie_phy_sequence[i];

		pcie_wr(pcie_phy, t->offset, t->value);
		if (t->delay_us != 0) {
			delay_for_interval(t->delay_us, NSEC_PER_USEC);
		}
	}
	/* qmp_pcie_power_on(): release the PCS reset, start SerDes and PCS, then wait for the PHY */
	value = pcie_rd(pcie_phy, PCIE_PHY_SW_RESET);
	pcie_wr(pcie_phy, PCIE_PHY_SW_RESET, value & ~1u);
	value = pcie_rd(pcie_phy, PCIE_PHY_START_CTRL);
	pcie_wr(pcie_phy, PCIE_PHY_START_CTRL, value | 0x3u);
	delay_for_interval(1, NSEC_PER_MSEC);
	for (unsigned wait = 0; wait < 100; wait++) {
		if ((pcie_rd(pcie_phy, PCIE_PHY_PCS_STATUS) & (1u << 6)) == 0) {
			break;
		}
		delay_for_interval(100, NSEC_PER_USEC);
	}
	f.cbcr1 = pcie_rd(pcie_phy, PCIE_PHY_PCS_STATUS);

	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	a750_pcie_rc_setup(dbi, &f);

	/* --- the remaining steps of the reference's stock profile (WifiPciePolicy.h) --- */
	pcie_wr(pcie_gcc, GCC_PCIE_0_PIPE_MUX, 0);      /* 0 = the PHY's pipe clock */
	delay_for_interval(1, NSEC_PER_MSEC);
	for (unsigned i = 0; i < 10; i++) {              /* PHY 0x214 bit 6 must fall */
		if (!(pcie_rd(pcie_phy, PCIE_PHY_STATUS_214) & (1u << 6))) {
			break;
		}
		delay_for_interval(1, NSEC_PER_MSEC);
	}
	f.ra[3] = pcie_rd(pcie_phy, PCIE_PHY_STATUS_214);
	if (dbi != 0) {
		uint32_t sid = pcie_rd(pcie_parf, PCIE_PARF_SID_CTRL);

		f.ra[4] = sid;
		if (sid & 1u) {                          /* clear the BDF-to-SID words while bypassed */
			for (unsigned i = 0; i < 256; i++) {
				pcie_wr(pcie_parf, PCIE_PARF_SID_TABLE + i * 4, 0);
			}
		}
		f.ra[5] = pcie_rd(dbi, 0x00);
	f.parf_words[1] = pcie_cesta_status;
	f.parf_words[2] = pcie_cesta_geometry;
		pcie_wr(pcie_parf, PCIE_PARF_CFG_BITS_3REG,
		    pcie_rd(pcie_parf, PCIE_PARF_CFG_BITS_3REG) | (1u << 8));
		pcie_wr(dbi, PCIE_DBI_LANE_SKEW, pcie_rd(dbi, PCIE_DBI_LANE_SKEW) | (1u << 5));
	}
	delay_for_interval(10, NSEC_PER_MSEC);           /* the DT's endpoint latency */

	/*
	 * What giulia_wifi_link.h does on this exact board (UniXNU-OnePlus-Ace5):
	 *   - release PERST# by setting bit 1 of the pin's output register,
	 *   - then START THE LTSSM by writing bit 8 of PARF 0x1b0. The port never did this, and with
	 *     the state machine stopped the link stays in Detect.Quiet however good the PHY is.
	 *   - the link is up when ELBI bit 10 and the root port's link status bit 29 are both set.
	 */
	f.ok = 333; pcie_leave_findings(&f);
	before = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF);
	pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF, before | 2u);
	delay_for_interval(1, NSEC_PER_MSEC);

	/* a750_pcie_link_start: the state machine is enabled only now */
	if (dbi != 0) {
		value = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
		pcie_wr(pcie_parf, PCIE_PARF_LTSSM, value | (1u << 8));
		f.ok = 334; pcie_leave_findings(&f);
		delay_for_interval(1, NSEC_PER_MSEC);
	}

	/* the stock profile polls 21 times; that was not enough here - the state machine was still in
	 * Config.LinkwidthStart when the loop ended, so it gets a full second */
	for (unsigned i = 0; i < 200; i++) {
		delay_for_interval(5, NSEC_PER_MSEC);
		if (dbi == 0) {
			break;
		}
		elbi = pcie_rd(dbi, 0xf28);
		link_status = pcie_rd(dbi, 0x80);
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if ((link_status & (1u << 29)) || state >= 0x10) {
			link = true;
			break;
		}
	}
	if (link && dbi != 0) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
		}
	}
	f.ok = link ? 335 : 336;
	f.gdscr = state;
	f.phy_gdscr = link_status;
	f.cbcr0 = elbi;
	f.ra[0] = pcie_rd(pcie_phy, PCIE_PHY_STATUS_214);
	f.ra[1] = pcie_rd(pcie_parf, 0x2c4);
	f.ra[2] = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	f.parf_words[0] = vendor;
	pcie_leave_findings(&f);
	printf("pcie: 33: perst out was %u; state %#x, link %#x, endpoint %#x\n", before, state,
	    link_status, vendor);
	return link;
}


/*
 * msm_pcie_enable()'s very first step, and Android's pinctrl does the same before the controller
 * is configured at all: PERST# is switched to gpio and driven low *first*, with nothing else
 * touched, and only then do the supplies, the clocks, the PARF and the PHY come up.
 */
static bool a750_pcie_perst_first(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi;
	uint32_t value, state = 0, link_status = 0, vendor = 0;
	bool link = false;

	if (!pcie_map()) {
		return false;
	}
	/* 1. the pin, before anything else */
	f.ok = 340; pcie_leave_findings(&f);
	a750_pcie_set_pin(PCIE_PERST_GPIO, PCIE_TLMM_PULL_DOWN | PCIE_TLMM_CFG_OE, 0);
	delay_for_interval(2, NSEC_PER_MSEC);
	f.ok = 341; pcie_leave_findings(&f);

	/* 2. the supplies */
	if (!a750_pcie_staged_power()) {
		f.ok = 349; pcie_leave_findings(&f); return false;
	}
	delay_for_interval(20, NSEC_PER_MSEC);

	/* 3. controller: domains, clocks, resets */
	f.ok = 342; pcie_leave_findings(&f);
	a750_pcie_step1();
	delay_for_interval(5, NSEC_PER_MSEC);

	/* 4. PARF */
	pcie_wr(pcie_parf, PCIE_PARF_DEVICE_TYPE, 4);
	value = pcie_rd(pcie_parf, PCIE_PARF_PHY_CTRL);
	pcie_wr(pcie_parf, PCIE_PARF_PHY_CTRL, value & ~1u);
	pcie_wr(pcie_parf, PCIE_PARF_DBI_BASE, (uint32_t)PCIE_DBI_PHYS);
	pcie_wr(pcie_parf, PCIE_PARF_SLV_SPACE, 0);
	pcie_wr(pcie_parf, PARF_SYS_CTRL, pcie_rd(pcie_parf, PARF_SYS_CTRL) & ~(1u << 29));

	/* 5. the PHY */
	f.ok = 343; pcie_leave_findings(&f);
	for (unsigned i = 0; i < sizeof(pcie_phy_sequence) / sizeof(pcie_phy_sequence[0]); i++) {
		const struct pcie_phy_triplet *t = &pcie_phy_sequence[i];

		pcie_wr(pcie_phy, t->offset, t->value);
		if (t->delay_us != 0) {
			delay_for_interval(t->delay_us, NSEC_PER_USEC);
		}
	}
	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	a750_pcie_rc_setup(dbi, &f);

	/* 6. release */
	f.ok = 344; pcie_leave_findings(&f);
	pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF, 1);
	delay_for_interval(20, NSEC_PER_MSEC);

	for (unsigned wait = 0; wait < 500; wait++) {
		state = pcie_rd(pcie_parf, PCIE_PARF_LTSSM) & PCIE_PARF_LTSSM_STATE;
		if (dbi != 0) {
			link_status = pcie_rd(dbi, 0x80);
			if (link_status & (1u << 13)) {
				link = true;
				break;
			}
		}
		if (state >= 0x11) {
			link = true;
			break;
		}
		delay_for_interval(10, NSEC_PER_MSEC);
	}
	if (link && dbi != 0) {
		vm_offset_t ecam = ml_io_map_unmappable(PCIE_DBI_PHYS + 0x100000, 0x1000, VM_WIMG_WCOMB);

		if (ecam != 0) {
			vendor = pcie_rd(ecam, 0x00);
		}
	}
	f.ok = link ? 345 : 346;
	f.gdscr = state;
	f.phy_gdscr = link_status;
	f.parf_words[0] = vendor;
	pcie_leave_findings(&f);
	printf("pcie: 34: state %#x, link %#x, endpoint %#x\n", state, link_status, vendor);
	return link;
}


/*
 * The smallest possible experiment: one write to the pin's configuration register and nothing
 * else - no OUT, no supplies, no controller. If this alone takes the phone down, the pin cannot
 * be touched from here; if it does not, the earlier resets came from somewhere else.
 */
static bool a750_pcie_pin_only(uint32_t act)
{
	struct pcie_findings f = { 0 };
	uint32_t cfg, in, out;

	if (pcie_tlmm == 0) {
		pcie_tlmm = ml_io_map_unmappable(PCIE_TLMM_PHYS, PCIE_TLMM_SIZE, VM_WIMG_IO);
	}
	if (pcie_tlmm == 0) {
		f.ok = 351; pcie_leave_findings(&f); return false;
	}
	/* read first */
	cfg = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_CFG);
	in = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + 0x04);
	out = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF);
	f.ok = 350; f.gdscr = cfg; f.phy_gdscr = in; f.cbcr0 = out;
	pcie_leave_findings(&f);               /* the page says: we are about to write */

	if (act == 0) {
		return true;                    /* read only */
	}
	/* configure: gpio function, output, pull-down */
	pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_CFG,
	    PCIE_TLMM_PULL_DOWN | PCIE_TLMM_CFG_OE);
	__asm__ volatile("dsb sy" ::: "memory");
	delay_for_interval(2, NSEC_PER_MSEC);

	f.ok = 352;                             /* the CFG write did not take the phone down */
	f.gdscr = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_CFG);
	f.phy_gdscr = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + 0x04);
	pcie_leave_findings(&f);

	if (act == 1) {
		return true;                    /* CFG only */
	}
	/* and now the output */
	pcie_wr(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF, 0);
	__asm__ volatile("dsb sy" ::: "memory");
	delay_for_interval(2, NSEC_PER_MSEC);
	f.ok = 353;                             /* the OUT write did not take it down either */
	f.gdscr = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_CFG);
	f.cbcr0 = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + PCIE_TLMM_OUT_OFF);
	pcie_leave_findings(&f);
	return true;
}


/*
 * Which pins can be read at all: the battery driver reads 0 and 1 every few seconds and is fine,
 * so 0 is the control; 50 is used by nothing on this board; 94 is PERST#. A marker goes in the
 * shared page before each read.
 */
static bool a750_pcie_pin_sweep(void)
{
	static const uint32_t pins[] = { 0, 50, 94 };
	struct pcie_findings f = { 0 };

	if (pcie_tlmm == 0) {
		pcie_tlmm = ml_io_map_unmappable(PCIE_TLMM_PHYS, PCIE_TLMM_SIZE, VM_WIMG_IO);
	}
	if (pcie_tlmm == 0) {
		f.ok = 354; pcie_leave_findings(&f); return false;
	}
	for (unsigned i = 0; i < 3; i++) {
		uint32_t cfg, in, out;

		f.ok = 355 + i;                 /* about to read pins[i] */
		f.gdscr = pins[i];
		pcie_leave_findings(&f);

		cfg = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(pins[i]) + PCIE_TLMM_CFG);
		in = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(pins[i]) + 0x04);
		out = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(pins[i]) + PCIE_TLMM_OUT);

		f.ok = 360 + i;                 /* the read of pins[i] did not take the phone down */
		f.gdscr = pins[i];
		f.phy_gdscr = cfg;
		f.cbcr0 = in;
		f.cbcr1 = out;
		pcie_leave_findings(&f);
		printf("pcie: 35: gpio %u: cfg %#x in %#x out %#x\n", pins[i], cfg, in, out);
	}
	return true;
}


/*
 * The same reads, but the values go to the kernel log instead of the shared page: if this survives
 * while the version that wrote the shared page did not, the page write (not the pin) is what took
 * the phone down.
 */
static bool a750_pcie_pin_log(void)
{
	static const uint32_t pins[] = { 0, 94, 95 };
	volatile uint32_t *base;

	base = redwood_tlmm_base();
	if (base == NULL) {
		base = (volatile uint32_t *)ml_io_map_unmappable(PCIE_TLMM_PHYS, PCIE_TLMM_SIZE, VM_WIMG_IO);
	}
	if (base == NULL) {
		printf("pcie: 36: tlmm cannot be mapped\n");
		return false;
	}
	printf("pcie: 36: tlmm at %#lx\n", (unsigned long)(uintptr_t)base);
	for (unsigned i = 0; i < sizeof(pins) / sizeof(pins[0]); i++) {
		uint32_t off = pins[i] * 0x1000u;

		printf("pcie: 36: gpio %u: cfg %#x in %#x out %#x\n", pins[i],
		    *(volatile uint32_t *)((uintptr_t)base + off + 0x00),
		    *(volatile uint32_t *)((uintptr_t)base + off + 0x04),
		    *(volatile uint32_t *)((uintptr_t)base + off + 0x08));
	}
	printf("pcie: 36: all three read; the pin controller is reachable from here\n");
	return true;
}


extern int redwood_pin_read(unsigned pin, uint32_t *cfg, uint32_t *in, uint32_t *out);

/*
 * The comparison: the same reads, made through the battery driver's own helpers (its mapping, its
 * index arithmetic). If these come back and the PCIe code's own reads did not, the fault was in
 * that code.
 */
static bool a750_pcie_pin_via_battery(void)
{
	static const uint32_t pins[] = { 0, 94, 95 };
	uint32_t cfg, in, out;
	int got;

	printf("pcie: 36b: reading through the battery driver\n");
	for (unsigned i = 0; i < sizeof(pins) / sizeof(pins[0]); i++) {
		cfg = in = out = 0;
		got = redwood_pin_read(pins[i], &cfg, &in, &out);
		printf("pcie: 36b: gpio %u: %s cfg %#x in %#x out %#x\n", pins[i],
		    got ? "read" : "no mapping", cfg, in, out);
	}
	printf("pcie: 36b: done\n");
	return true;
}


/* The one channel that always works: a panic. Its text goes to the screen and into the log the
 * loader hands back, so the numbers cannot be lost to a ring that wraps first. */
static bool a750_pcie_perst_panic(void)
{
	a750_pcie_perst_only();
	panic("pcie330: ok %d, state %#x, link %#x, perst %#x", redwood_pcie_marker,
	    pcie_last.gdscr, pcie_last.phy_gdscr, pcie_last.cbcr0);
	return true;
}


/*
 * Read only: what the boot loader left. PARF_LTSSM's bit 8 was seen set (0x100) before the port
 * wrote anything, which may mean the link was already trained - in which case every later "init"
 * was undoing it. Nothing is written here.
 */
static bool a750_pcie_is_link_up(void)
{
	struct pcie_findings f = { 0 };
	vm_offset_t dbi, ecam;
	uint32_t ltssm, link, vendor = 0, type = 0;

	if (!pcie_map()) {
		f.ok = 397; pcie_leave_findings(&f); return false;
	}
	/* The block is powered down 25 seconds into the boot (nothing drives it), and reading a
	 * powered-down PCIe block aborts - so the supplies and the clocks go on first. This is the
	 * state the boot loader left, then, not a fresh one. */
	if (!a750_pcie_staged_power()) {
		f.ok = 396; pcie_leave_findings(&f); return false;
	}
	delay_for_interval(10, NSEC_PER_MSEC);
	a750_pcie_step1();
	delay_for_interval(5, NSEC_PER_MSEC);
	f.ok = 395; pcie_leave_findings(&f);        /* marker: powered, about to read */
	ltssm = pcie_rd(pcie_parf, PCIE_PARF_LTSSM);
	dbi = ml_io_map_unmappable(PCIE_DBI_PHYS, PCIE_DBI_SIZE, VM_WIMG_WCOMB);
	link = (dbi != 0) ? pcie_rd(dbi, 0x80) : 0;
	/* ECAM is deliberately not touched: reading configuration space with no link up takes the
	 * phone down (an external abort the SoC escalates), and that is what the first version of
	 * this check did. PARF_LTSSM and the DBI link register are safe and say enough. */
	ecam = 0;
	/* are the pin registers readable at all, and what do they hold? */
	if (pcie_tlmm == 0) {
		pcie_tlmm = ml_io_map_unmappable(PCIE_TLMM_PHYS, PCIE_TLMM_SIZE, VM_WIMG_IO);
	}
	if (pcie_tlmm != 0) {
		f.parf_words[2] = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + 0x00);   /* cfg */
		f.parf_words[3] = pcie_rd(pcie_tlmm, PCIE_TLMM_GPIO(PCIE_PERST_GPIO) + 0x04);   /* out */
		f.cbcr1 = pcie_rd(pcie_tlmm, PCIE_PDC_WAKE_18);                                  /* gpio18 intr */
	}

	f.ok = (link & (1u << 13)) ? 391 : 392;         /* 391: the link was already up */
	f.gdscr = ltssm;
	f.phy_gdscr = link;
	f.cbcr0 = vendor;
	f.cbcr1 = type;
	f.parf_words[0] = dbi;
	f.parf_words[1] = ecam;
	pcie_leave_findings(&f);
	return true;
}


/*
 * The state manager takeover, ported from the reference UEFI driver (WifiPcieCesta.h, gce_take):
 * the PCIe power states are not driven by writing the sequencer's registers directly - the CRM
 * keeps two vote banks and a running program, and D0 is reached by copying the votes into the other
 * bank, publishing it through 0x1020 and waiting for the clock block to report performance level 4.
 */
#define PCIE_CRM_PHYS       0x1d05000UL
#define PCIE_SM_PHYS        0x1d07000UL
#define PCIE_CLOCK_PHYS     0x1d01000UL
#define PCIE_D0_PERF        4u

static vm_offset_t pcie_crm, pcie_sm, pcie_clock;

static uint32_t pcie_crm_rd(uint32_t off)
{
	return pcie_rd(pcie_crm, off);
}

static void pcie_crm_wr(uint32_t off, uint32_t value)
{
	pcie_wr(pcie_crm, off, value);
}

static uint32_t pcie_gce_reg(unsigned type, unsigned channel, unsigned power, unsigned resource,
    unsigned count)
{
	static const unsigned off[2][5] = { { 0, 0x40, 0x80, 0x600, 0x640 },
	                                    { 0xc0, 0x140, 0x680, 0x700, 0x780 } };

	return 0x200 + off[type][power] + 4 * (channel * count + resource);
}

static bool pcie_gce_switch(unsigned channel)
{
	uint32_t mask = 1u << channel;

	pcie_crm_wr(0x1020, mask);
	for (unsigned i = 0; i < 100; i++) {
		uint32_t busy = pcie_crm_rd(0x1000);

		if (busy == 0xffffffffu) {
			return false;
		}
		if (busy == mask && pcie_crm_rd(0x1020) == mask) {
			return true;
		}
		delay_for_interval(100, NSEC_PER_USEC);
	}
	return false;
}

static const uint32_t pcie_gce_code[13] = {
	0x1c018081, 0x70074002, 0x50028000, 0x28007003, 0x80804002, 0x70021c01, 0x18001802,
	0x70005000, 0x10004000, 0x80814002, 0x18001c01, 0x1c018080, 0x100
};
static const uint32_t pcie_gce_branch[7] = { 4, 0x1c, 0x24, 0x2c, 0, 0, 0 };

static bool a750_pcie_cesta_take(void)
{
	static uint32_t old[2][2][5][16];
	uint32_t geometry, geometry2, enable, update, busy, start, control, mask;
	unsigned perf_count, node_count, source, target;
	bool link_out;

	pcie_crm = ml_io_map_unmappable(PCIE_CRM_PHYS, 0x3000, VM_WIMG_IO);
	pcie_sm = ml_io_map_unmappable(PCIE_SM_PHYS, 0x7000, VM_WIMG_IO);
	pcie_clock = ml_io_map_unmappable(PCIE_CLOCK_PHYS, 0x1000, VM_WIMG_IO);
	if (pcie_crm == 0 || pcie_sm == 0 || pcie_clock == 0) {
		pcie_cesta_status = 401;
		return false;
	}
	geometry = pcie_crm_rd(4);
	geometry2 = pcie_crm_rd(8);
	enable = pcie_crm_rd(0x0c);
	perf_count = (geometry >> 8) & 15;
	node_count = (geometry2 >> 26) & 31;
	printf("pcie: cesta: geometry %#x/%#x enable %#x perf %u nodes %u\n", geometry, geometry2,
	    enable, perf_count, node_count);
	pcie_cesta_geometry = geometry;
	if (!enable || enable == 0xffffffffu || ((geometry >> 16) & 15) != 2 ||
	    ((geometry >> 4) & 15) != 2 || (geometry & 15) != 5 || !perf_count || perf_count > 8 ||
	    !node_count || node_count > 16) {
		pcie_cesta_status = 402;
		return false;
	}
	update = pcie_crm_rd(0x1020);
	busy = pcie_crm_rd(0x1000);
	if (update != busy || (update != 0 && update != 1 && update != 2)) {
		pcie_cesta_status = 403;
		return false;
	}
	source = (update == 2) ? 1 : 0;
	target = update ? (source ^ 1) : 0;

	for (unsigned channel = 0; channel < 2; channel++) {
		for (unsigned type = 0; type < 2; type++) {
			unsigned count = type ? node_count : perf_count;

			for (unsigned power = 0; power < 5; power++) {
				for (unsigned r = 0; r < count; r++) {
					old[channel][type][power][r] =
					    pcie_crm_rd(pcie_gce_reg(type, channel, power, r, count));
				}
			}
		}
	}

	start = pcie_rd(pcie_sm, 0x1090);
	control = pcie_rd(pcie_sm, 0x1040);
	mask = pcie_rd(pcie_sm, 0x1048);
	if (start == 0xffffffffu || control > 1 || mask > 1) {
		pcie_cesta_status = 405;
		return false;
	}

	/* the two overrides cleared, the sequencer's program loaded if it is not running */
	pcie_wr(pcie_sm, 0x1040, 0);
	pcie_wr(pcie_sm, 0x1048, 0);
	if (!(start & 1u)) {
		for (unsigned i = 0; i < 13; i++) {
			pcie_wr(pcie_sm, i * 4, pcie_gce_code[i]);
		}
		for (unsigned i = 0; i < 7; i++) {
			pcie_wr(pcie_sm, 0x1000 + i * 4, pcie_gce_branch[i]);
		}
	}
	pcie_wr(pcie_sm, 0x1090, start | 1u);

	/* the votes, with D0 (level 4) requested for the performance rows */
	for (unsigned type = 0; type < 2; type++) {
		unsigned count = type ? node_count : perf_count;

		for (unsigned power = 0; power < 5; power++) {
			for (unsigned r = 0; r < count; r++) {
				uint32_t value = old[source][type][power][r];

				if (!type && power < 2 && r == 0 && value < PCIE_D0_PERF) {
					value = PCIE_D0_PERF;
				}
				pcie_crm_wr(pcie_gce_reg(type, target, power, r, count), value);
			}
		}
	}
	if (!pcie_gce_switch((unsigned)target)) {
		pcie_cesta_status = 406;
		return false;
	}
	for (unsigned i = 0; i < 1000; i++) {
		uint32_t perf = pcie_rd(pcie_clock, 0x0c);

		if (perf >= PCIE_D0_PERF && perf <= 5) {
			pcie_cesta_status = 410;
			pcie_cesta_perf = perf;
			return true;
		}
		if (perf == 0xffffffffu) {
			pcie_cesta_status = 404;
			return false;
		}
		delay_for_interval(100, NSEC_PER_USEC);
	}
	printf("pcie: cesta: D0 never reported\n");
	link_out = false;
	(void)link_out;
	return false;
}

#endif /* GIULIA_PCIE_H */
