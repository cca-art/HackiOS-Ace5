/*
 * /dev/redwood-touch: a queue of touch samples (see sys/redwood_input.h).
 */
#include <kern/clock.h>
#include <kern/locks.h>
#include <kern/thread_call.h>
#include <libkern/libkern.h>
#include <miscfs/devfs/devfs.h>
#include <sys/conf.h>
#include <sys/errno.h>
#include <sys/proc.h>
#include <sys/redwood_input.h>
#include <sys/systm.h>
#include <sys/uio.h>
#include <pexpert/pexpert.h>
#include <mach/vm_param.h>
#include <vm/memory_types.h>
extern vm_offset_t ml_io_map_unmappable(vm_offset_t phys_addr, vm_size_t size, unsigned int wimg);
#include "giulia_pcie.h"

#define TOUCH_QUEUE     512             /* records; a power of two */

/*
 * Boot-arg touch_lat=1: for measuring how long a touch takes to reach the panel, a line for every
 * sample posted ("tl: p TYPE FINGER X Y at US", the time in microseconds of mach_absolute_time),
 * to be matched with the window server's lines about reading it (userland/src/inject.c), drawing
 * (eagl.c) and the display driver's about the frame (MiniIOMobileFramebuffer.cpp): see
 * tools/latency.py.
 */
static uint32_t touch_lat = 2;          /* 2: not yet looked up */

extern void loader_log_line(const char *line);

/*
 * A "tl:" line, for the kernel's drivers: into the loader's log as it is written -- the kernel's own
 * log keeps only the last of a run, and a live look at the loader's (XL_FOLLOW) then misses nothing.
 */
void redwood_tl(const char *format, ...) __printflike(1, 2);

void
redwood_tl(const char *format, ...)
{
	char line[192];
	va_list list;

	va_start(list, format);
	vsnprintf(line, sizeof(line), format, list);
	va_end(list);
	loader_log_line(line);
}

static bool
latency_lines(void)
{
	if (touch_lat == 2) {
		uint32_t on = 0;

		touch_lat = PE_parse_boot_argn("touch_lat", &on, sizeof(on)) && on != 0;
	}
	return touch_lat != 0;
}

static LCK_GRP_DECLARE(touch_lck_grp, "redwood-touch");
static LCK_MTX_DECLARE(touch_lock, &touch_lck_grp);
static struct redwood_touch touch_queue[TOUCH_QUEUE];
static uint32_t touch_head, touch_tail;        /* read from head, add at tail */

/*
 * The way out when nothing else is at hand: five fingers held on the screen for a second and a
 * half end the run -- control goes back to the loader, as when loader_return_after expires.
 * Only a driver's fingers count, not samples a program writes to the device.
 */
#define EXIT_FINGERS    5
#define EXIT_HOLD_MS    1500

extern void loader_return(void);

static thread_call_t exit_call;
static uint32_t fingers_down;           /* one bit for each finger a driver says is down */

static void
exit_hold_elapsed(__unused thread_call_param_t p0, __unused thread_call_param_t p1)
{
	printf("\n--- %d fingers held on the screen for %d ms: back to the loader ---\n", EXIT_FINGERS, EXIT_HOLD_MS);
	redwood_adreno_stop();
	loader_return();
}

/* With touch_lock held. */
static void
count_fingers(uint32_t type, uint32_t finger)
{
	int before = __builtin_popcount(fingers_down), now;
	uint64_t deadline;

	if (finger >= 32 || exit_call == NULL || (type != REDWOOD_TOUCH_DOWN && type != REDWOOD_TOUCH_UP)) {
		return;
	}
	if (type == REDWOOD_TOUCH_DOWN) {
		fingers_down |= 1u << finger;
	} else {
		fingers_down &= ~(1u << finger);
	}
	now = __builtin_popcount(fingers_down);
	if (now >= EXIT_FINGERS && before < EXIT_FINGERS) {
		clock_interval_to_deadline(EXIT_HOLD_MS, NSEC_PER_MSEC, &deadline);
		thread_call_enter_delayed(exit_call, deadline);
	} else if (now < EXIT_FINGERS && before >= EXIT_FINGERS) {
		thread_call_cancel(exit_call);
	}
}

static void
touch_post(uint32_t type, uint32_t finger, uint32_t x, uint32_t y, bool from_driver)
{
	struct redwood_touch *t;

	lck_mtx_lock(&touch_lock);
	if (touch_tail - touch_head == TOUCH_QUEUE) {
		touch_head++;                   /* nobody reads: drop the oldest */
	}
	t = &touch_queue[touch_tail++ % TOUCH_QUEUE];
	t->time = mach_absolute_time();
	if (latency_lines()) {
		uint64_t ns;

		absolutetime_to_nanoseconds(t->time, &ns);
		redwood_tl("tl: p %u %u %u %u at %llu\n", type, finger, x, y, ns / 1000);
	}
	t->type = type;
	t->finger = finger;
	t->x = x > 65535 ? 65535 : x;
	t->y = y > 65535 ? 65535 : y;
	if (from_driver) {
		count_fingers(type, finger);
	}
	lck_mtx_unlock(&touch_lock);
	wakeup(&touch_queue);
}

void
redwood_touch_post(uint32_t type, uint32_t finger, uint32_t x, uint32_t y)
{
	touch_post(type, finger, x, y, true);
}

static int
touch_open(__unused dev_t dev, __unused int flags, __unused int devtype, __unused struct proc *p)
{
	return 0;
}

static int
touch_close(__unused dev_t dev, __unused int flags, __unused int devtype, __unused struct proc *p)
{
	return 0;
}

static int
touch_read(__unused dev_t dev, struct uio *uio, __unused int ioflag)
{
	struct redwood_touch t;
	int error = 0, moved = 0;

	lck_mtx_lock(&touch_lock);
	while (touch_head == touch_tail) {
		error = msleep(&touch_queue, &touch_lock, PZERO | PCATCH, "redwood-touch", NULL);
		if (error) {
			lck_mtx_unlock(&touch_lock);
			return error;
		}
	}
	while (touch_head != touch_tail && uio_resid(uio) >= (user_ssize_t)sizeof(t)) {
		t = touch_queue[touch_head++ % TOUCH_QUEUE];
		lck_mtx_unlock(&touch_lock);
		error = uiomove((caddr_t)&t, sizeof(t), uio);
		lck_mtx_lock(&touch_lock);
		if (error) {
			break;
		}
		moved++;
	}
	lck_mtx_unlock(&touch_lock);
	return moved ? 0 : error;
}

static int
touch_write(__unused dev_t dev, struct uio *uio, __unused int ioflag)
{
	struct redwood_touch t;
	int error = 0;

	while (uio_resid(uio) >= (user_ssize_t)sizeof(t)) {
		error = uiomove((caddr_t)&t, sizeof(t), uio);
		if (error) {
			break;
		}
		if (t.type < REDWOOD_TOUCH_DOWN || t.type > REDWOOD_BUTTON_UP) {
			return EINVAL;
		}
		touch_post(t.type, t.finger, t.x, t.y, false);
	}
	return error;
}

static const struct cdevsw touch_cdevsw = {
	.d_open = touch_open, .d_close = touch_close, .d_read = touch_read, .d_write = touch_write,
	.d_ioctl = eno_ioctl, .d_stop = eno_stop, .d_reset = eno_reset, .d_select = eno_select,
	.d_mmap = eno_mmap, .d_strategy = eno_strat, .d_type = 0
};

extern void giulia_s3910_init(void);

/* whatever the PCIe steps last concluded, for the battery thread to print (its lines do reach
 * the log the loader can read, the pcie steps' own ones do not) */
int redwood_pcie_marker = -1;


/* The PCIe steps run here, a few seconds after the system is up, so that what they find is in the
 * log when it is read (pcie_delay=SECONDS, 20 by default). */
static void
pcie_thread(__unused void *parameter, __unused wait_result_t result)
{
	uint32_t delay = 20;

	PE_parse_boot_argn("pcie_delay", &delay, sizeof(delay));
	delay_for_interval(delay * 1000, NSEC_PER_MSEC);
	printf("pcie: the steps begin %u seconds in\n", delay);
	/* Repeatedly: the log is a ring of the last kilobytes, so the last copy of this is the one
	 * that is there to read. */
	for (unsigned n = 0; n < 12; n++) {
		printf("pcie: tick %u\n", n);
		a750_pcie_step1();
		delay_for_interval(10 * 1000, NSEC_PER_MSEC);
	}
}


/* The WLAN rails are asked for here, a few seconds in: the sequencer takes a request and answers
 * nothing at the very start of the boot (steps that run later always got their answer). */
static void
pcie_late_thread(__unused void *parameter, __unused wait_result_t result)
{
	uint32_t delay = 20;

	PE_parse_boot_argn("pcie_late", &delay, sizeof(delay));
	delay_for_interval(delay * 1000, NSEC_PER_MSEC);
	printf("pcie: the WLAN supplies are asked for %u seconds in\n", delay);
	a750_pcie_wlan_power();
}


/* The PCIe steps cannot run where the drivers initialise: delay_for_interval does not work yet and
 * the kernel simply stops there (seen: the log froze right after the buttons). They run from a
 * thread once the system is up, pcie_delay seconds in (25 by default). */
static void
pcie_dispatch(void)
{
uint32_t pcie = 0;
	bool parsed = PE_parse_boot_argn("pcie", &pcie, sizeof(pcie));

		printf("redwood-input: the pcie boot argument: parsed %d, value %u\n", parsed, pcie);
		if (parsed && pcie == 390) {
			a750_pcie_is_link_up();
		} else if (parsed && pcie == 335) {
			a750_pcie_perst_panic();
		} else if (parsed && pcie == 361) {
			a750_pcie_pin_via_battery();
		} else if (parsed && pcie == 360) {
			a750_pcie_pin_log();
		} else if (parsed && pcie == 355) {
			a750_pcie_pin_sweep();
		} else if (parsed && pcie >= 350 && pcie <= 352) {
			a750_pcie_pin_only(pcie - 350);
		} else if (parsed && pcie == 340) {
			a750_pcie_perst_first();
		} else if (parsed && pcie == 330) {
			a750_pcie_perst_only();
		} else if (parsed && pcie == 320) {
			a750_pcie_unixnu_order();
		} else if (parsed && pcie == 300) {
			a750_pcie_cmddb_dump();
		} else if (parsed && pcie == 280) {
			a750_pcie_full_with_perst();
		} else if (parsed && pcie == 270) {
			a750_pcie_vendor_link();
		} else if (parsed && pcie == 260) {
			a750_pcie_sm_bring_up();
		} else if (parsed && pcie == 250) {
			a750_pcie_with_perst();
		} else if (parsed && pcie == 240) {
			a750_pcie_staged_bring_up();
		} else if (parsed && pcie >= 231 && pcie <= 239) {
			a750_pcie_one_rail(pcie - 230);
		} else if (parsed && pcie == 220) {
			a750_pcie_rails_only();
		} else if (parsed && pcie == 200) {
			a750_pcie_wlan_power();
			delay_for_interval(50, NSEC_PER_MSEC);
			a750_pcie_perst_sequence();
		} else if (parsed && pcie == 191) {
			a750_pcie_never_write_ltssm();
		} else if (parsed && pcie == 190) {
			a750_pcie_wlan_power();
			delay_for_interval(20, NSEC_PER_MSEC);
			a750_pcie_step1();
			delay_for_interval(5, NSEC_PER_MSEC);
			a750_pcie_dbi_diag();
		} else if (parsed && pcie == 180) {
			a750_pcie_vendor_order();
		} else if (parsed && pcie == 172) {
			a750_pcie_wlan_power();
			delay_for_interval(20, NSEC_PER_MSEC);
			a750_pcie_sm_write();
			delay_for_interval(20, NSEC_PER_MSEC);
			a750_pcie_after_sm();
			delay_for_interval(10, NSEC_PER_MSEC);
			a750_pcie_dbi_base();
		} else if (parsed && pcie == 171) {
			a750_pcie_wlan_power();
			delay_for_interval(20, NSEC_PER_MSEC);
			a750_pcie_sm_write();
			delay_for_interval(20, NSEC_PER_MSEC);
			a750_pcie_after_sm();
		} else if (parsed && pcie == 170) {
			a750_pcie_wlan_power();
			delay_for_interval(20, NSEC_PER_MSEC);
			a750_pcie_sm_write();
		} else if (parsed && pcie == 160) {
			a750_pcie_full_bring_up();
		} else if (parsed && pcie == 152) {
			a750_pcie_link_no_gpio();
		} else if (parsed && pcie == 151) {
			a750_pcie_gpio_read();
		} else if (parsed && pcie == 150) {
			a750_pcie_bring_up();
		} else if (parsed && pcie == 140) {
			a750_pcie_rsc_test();
		} else if (parsed && pcie == 130) {
			a750_pcie_compare();
		} else if (parsed && pcie == 120) {
			/* at boot, synchronously: that is the path that gets an answer from the sequencer */
			a750_pcie_wlan_power();
		} else if (parsed && pcie == 111) {
			a750_pcie_cmddb_list();
		} else if (parsed && pcie == 110) {
			a750_pcie_wlan_probe();
		} else if (parsed && pcie == 106) {
			a750_pcie_start_link();
		} else if (parsed && pcie == 103) {
			a750_pcie_link_read();
		} else if (parsed && pcie == 102) {
			a750_pcie_sweep();
		} else if (parsed && pcie == 101) {
			a750_pcie_probe_only();
		} else if (parsed && pcie >= 100) {
			/* One small thing at a time: 100 means map and read only. */
			a750_pcie_read_only();
		} else if (parsed && pcie) {
			/* Here, at boot: the log is a ring of the last kilobytes, so its steps are read
			 * back from the ring early (or from the loader) instead of late. */
			a750_pcie_step1();
			if (pcie >= 2) {
				a750_pcie_step2();
			}
			if (pcie >= 3) {
				a750_pcie_step3();
			}
			if (pcie >= 4) {
				a750_pcie_step4();
			}
			if (pcie == 51) {
				a750_pcie_step5a();
			} else if (pcie >= 5) {
				a750_pcie_step5();
			}
		}
}

static void
pcie_boot_thread(__unused void *parameter, __unused wait_result_t result)
{
	uint32_t delay = 25;

	PE_parse_boot_argn("pcie_delay", &delay, sizeof(delay));
	delay_for_interval(delay * 1000, NSEC_PER_MSEC);
	printf("pcie: running the steps now\n");
	pcie_dispatch();
}

void
redwood_input_init(void)
{
	int major = cdevsw_add(-1, &touch_cdevsw);

	if (major < 0 || devfs_make_node(makedev(major, 0), DEVFS_CHAR, UID_ROOT, GID_WHEEL, 0666, "redwood-touch") == NULL) {
		printf("redwood-touch: cannot create the device\n");
	}
	exit_call = thread_call_allocate(exit_hold_elapsed, NULL);
	redwood_cpufreq_init();
	redwood_virtio_input_init();
	{
		uint32_t goodix = 1;

		/* touch_goodix=0: this board's panel is not Goodix's, leave its driver out */
		(void)PE_parse_boot_argn("touch_goodix", &goodix, sizeof(goodix));
		printf("input: goodix switch %u\n", goodix);
		if (goodix) {
			redwood_goodix_init();
		}
	}
	giulia_s3910_init();
	redwood_buttons_init();
	redwood_battery_init();
	redwood_ufs_init();
	redwood_net_init();
	{
		uint32_t want = 0;

		if (PE_parse_boot_argn("pcie", &want, sizeof(want)) && want != 0) {
			thread_t t;

			if (kernel_thread_start(pcie_boot_thread, NULL, &t) == KERN_SUCCESS) {
				thread_deallocate(t);
			}
		}
	}
	redwood_adreno_init();
	redwood_wifi_init();
	redwood_adsp_init();
}
