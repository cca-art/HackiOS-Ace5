/*
 * Battery monitor for Xiaomi redwood (POCO X5 Pro).
 *
 * Redwood selects PM7325B and qcom,battery-charger over PMIC GLINK/ADSP, not
 * the local PM7250B/QG layout.  The resident UEFI contains the matching
 * Qualcomm charger drivers.  xnuloader owns that firmware context on core 0,
 * polls it, and publishes a read-only cache; XNU only consumes that cache.
 * Charger limits and JEITA protection therefore remain firmware-owned.
 */
#include <kern/clock.h>
#include <kern/thread.h>
#include <libkern/libkern.h>
#include <mach/mach_types.h>
#include <pexpert/pexpert.h>
#include <mach/vm_param.h>
#include <vm/memory_types.h>
#include <sys/redwood_input.h>
#include <sys/sysctl.h>
#include <sys/systm.h>

extern vm_offset_t ml_io_map(vm_offset_t phys_addr, vm_size_t size);
extern vm_offset_t ml_io_map_unmappable(vm_offset_t phys_addr, vm_size_t size, unsigned int wimg);

#define LOADER_BATTERY_MAGIC            0x2154544142574452ULL
#define LOADER_BATTERY_VERSION          1
#define LOADER_BATTERY_VALID            (1u << 0)
#define LOADER_BATTERY_PRESENT          (1u << 1)
#define LOADER_BATTERY_CHARGER_PRESENT  (1u << 2)
#define LOADER_BATTERY_VOLTAGE_VALID    (1u << 3)
#define LOADER_BATTERY_CHARGING         (1u << 4)
#define LOADER_BATTERY_SOC_ESTIMATED    (1u << 5)
#define LOADER_PAGE_SIZE                0x4000UL

struct loader_battery {
	uint64_t magic;
	uint32_t version, size;
	volatile uint32_t sequence;
	uint32_t flags;
	int32_t soc_percent, voltage_mv, current_ma, temperature_c;
	uint32_t charger_action, polls, failures, reserved;
};

static volatile struct loader_battery *shared_battery;
/* Placeholder reading, boot-arg battery_fake=N: the Ace 5 has no path to the fuel gauge until the audio
 * DSP's battery manager runs (bsd/dev/redwood_adsp.c), and this port's loader hands over no sample.
 * With this set the power source reports a fixed percentage so the UI can be looked at; the log says so. */
static int battery_fake_percent = -1;
static int battery_soc_percent = -1, battery_voltage_mv = -1, battery_current_ma;
static int battery_temperature_c = -273, battery_present, battery_charger_present;
static int battery_charging, battery_soc_estimated, battery_charger_action = -1;
static uint64_t battery_updates, battery_failures;

/* for others in the kernel (the flashlight's thermal guard): -273 while it is not known */
int
redwood_battery_temperature(void)
{
	return battery_temperature_c;
}

SYSCTL_NODE(_kern, OID_AUTO, redwood, CTLFLAG_RW | CTLFLAG_LOCKED, 0, "redwood phone bits");
SYSCTL_INT(_kern_redwood, OID_AUTO, battery_soc, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_soc_percent, 0, "battery state of charge, 0..100 percent, or -1 if unknown");
SYSCTL_INT(_kern_redwood, OID_AUTO, battery_voltage_mv, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_voltage_mv, 0, "battery voltage in millivolts, or -1 if unknown");
SYSCTL_INT(_kern_redwood, OID_AUTO, battery_current_ma, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_current_ma, 0, "battery current reported by Qualcomm firmware, in milliamps");
SYSCTL_INT(_kern_redwood, OID_AUTO, battery_temperature_c, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_temperature_c, 0, "battery temperature reported by Qualcomm firmware, in Celsius");
SYSCTL_INT(_kern_redwood, OID_AUTO, battery_present, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_present, 0, "1 if Qualcomm firmware reports a battery");
SYSCTL_INT(_kern_redwood, OID_AUTO, battery_charger_present, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_charger_present, 0, "1 if Qualcomm firmware reports an attached charger");
SYSCTL_INT(_kern_redwood, OID_AUTO, battery_charging, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_charging, 0, "1 while an attached charger is charging a non-full battery");
SYSCTL_INT(_kern_redwood, OID_AUTO, battery_soc_estimated, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_soc_estimated, 0, "1 only when SOC had to be estimated from voltage");
SYSCTL_INT(_kern_redwood, OID_AUTO, battery_charger_action, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_charger_action, 0, "last Qualcomm charger action, for diagnostics");

static bool
battery_snapshot(struct loader_battery *out)
{
	uint32_t before, after;

	if (shared_battery == NULL) {
		return false;   /* started by battery_fake alone: there is no loader structure to read */
	}
	for (unsigned retry = 0; retry < 4; retry++) {
		before = shared_battery->sequence;
		if (before & 1) continue;
		__asm__ volatile ("dmb ishld" ::: "memory");
		memcpy(out, (const void *)(uintptr_t)shared_battery, sizeof(*out));
		__asm__ volatile ("dmb ishld" ::: "memory");
		after = shared_battery->sequence;
		if (before == after && !(after & 1)) return true;
	}
	return false;
}

void redwood_battery_report(const struct redwood_battery_state *b);   /* below, and to the IOKit side */
static int battery_source_dsp;
static struct redwood_battery_state last_gauge;
static bool have_last_gauge;
static bool gauge_started;

/* ---- the fuel gauge itself: TI BQ27541 at i2c address 0x55 ------------------------------- */

#define TLMM_PHYS       0x0F100000UL   /* the gpio bank sits 1 MB in, as the touch driver has it */    /* dt: f000000.pinctrl */
#define TLMM_SIZE       0x00100000UL
#define TLMM_STRIDE     0x1000UL
#define PIN_CFG         0x0
#define PIN_IN          0x4
#define PIN_OUT         0x8
#define CFG_FUNC_GPIO   0x0u
#define CFG_DRIVE_2MA   (1u << 6)
#define CFG_PULL_UP     (3u << 4)
#define CFG_OE          (1u << 9)       /* output enable; without it the pin is an input */

#define PIN_SDA         0               /* gpio0 */
#define PIN_SCL         1               /* gpio1 */
#define GAUGE_ADDRESS   0x55

#define BQ_REG_TEMP     0x06            /* 0.1 K */
#define BQ_REG_VOLT     0x08            /* mV */
#define BQ_REG_CURRENT  0x14            /* mA, signed */
#define BQ_REG_SOC      0x2C            /* percent */

extern int redwood_pcie_marker;

static volatile uint32_t *tlmm;

/* The same window, for the rest of the kernel: the pin controller is mapped once here and every
 * other driver borrows that mapping (a second ml_io_map_unmappable of it is what took the phone
 * down when the PCIe code tried to read gpio 0 through its own). */
volatile uint32_t *
redwood_tlmm_base(void)
{
	return tlmm;
}

/* The battery driver's own pin access, for a comparison run: if reading a pin through here is fine
 * while the PCIe code's own pointer arithmetic is not, the fault is in that code and not in the
 * pin controller. */
int
redwood_pin_read(unsigned pin, uint32_t *cfg, uint32_t *in, uint32_t *out)
{
	if (tlmm == NULL) {
		return 0;
	}
	if (cfg) {
		*cfg = tlmm[(pin * TLMM_STRIDE + PIN_CFG) / 4];
	}
	if (in) {
		*in = tlmm[(pin * TLMM_STRIDE + PIN_IN) / 4];
	}
	if (out) {
		*out = tlmm[(pin * TLMM_STRIDE + PIN_OUT) / 4];
	}
	return 1;
}
static int gauge_seen;

static uint32_t
pin_cfg_read(unsigned pin)
{
	return tlmm[(pin * TLMM_STRIDE + PIN_CFG) / 4];
}

static void
pin_cfg_write(unsigned pin, uint32_t value)
{
	tlmm[(pin * TLMM_STRIDE + PIN_CFG) / 4] = value;
}

static void
pin_out(unsigned pin, unsigned level)
{
	tlmm[(pin * TLMM_STRIDE + PIN_OUT) / 4] = level & 1u;
}

static unsigned
pin_in(unsigned pin)
{
	return tlmm[(pin * TLMM_STRIDE + PIN_IN) / 4] & 1u;
}

/* A few microseconds, by counting: I2C at 100 kHz needs 5 us a half period, and slow is safe. */
static void
i2c_delay(void)
{
	/* About 20 us a half period: well inside the gauge's 100 kHz, and long enough that its slow
	 * answers are not missed (at 1 us the first register read came back as 0 and the next one
	 * never finished). */
	for (volatile unsigned i = 0; i < 12000; i++) {
		__asm__ volatile ("" ::: "memory");
	}
}

/* The bus is open drain: a pin drives low with OE set and out 0, and is released (the pull-up
 * then holds it high) with OE clear. */
static void
sda_low(void)
{
	pin_cfg_write(PIN_SDA, CFG_FUNC_GPIO | CFG_DRIVE_2MA | CFG_PULL_UP | CFG_OE);
	pin_out(PIN_SDA, 0);
}

static void
sda_release(void)
{
	pin_cfg_write(PIN_SDA, CFG_FUNC_GPIO | CFG_DRIVE_2MA | CFG_PULL_UP);
}

static void
scl_low(void)
{
	pin_cfg_write(PIN_SCL, CFG_FUNC_GPIO | CFG_DRIVE_2MA | CFG_PULL_UP | CFG_OE);
	pin_out(PIN_SCL, 0);
}

static void
scl_release(void)
{
	pin_cfg_write(PIN_SCL, CFG_FUNC_GPIO | CFG_DRIVE_2MA | CFG_PULL_UP | CFG_OE);
	pin_out(PIN_SCL, 1);
}

/* bus recovery: when the device left SDA low, nine clocks walk it out of that state */
static void
i2c_recover(void)
{
	sda_release();
	for (unsigned i = 0; i < 9 && pin_in(PIN_SDA) == 0; i++) {
		scl_low();
		i2c_delay();
		scl_release();
		i2c_delay();
	}
}

static void
i2c_start(void)
{
	i2c_recover();
	sda_release();
	scl_release();
	i2c_delay();
	sda_low();
	i2c_delay();
	scl_low();
	i2c_delay();
}

static void
i2c_stop(void)
{
	sda_low();
	i2c_delay();
	scl_release();
	i2c_delay();
	sda_release();
	i2c_delay();
}

/* Returns 0 when the device acknowledged the byte. */
static int
i2c_write(uint8_t byte)
{
	for (unsigned bit = 0; bit < 8; bit++) {
		if (byte & 0x80) {
			sda_release();
		} else {
			sda_low();
		}
		i2c_delay();
		scl_release();
		i2c_delay();
		scl_low();
		byte <<= 1;
	}
	sda_release();                          /* the ninth clock: the device may pull it low */
	i2c_delay();
	scl_release();
	i2c_delay();
	int ack = pin_in(PIN_SDA) == 0;
	static int said;
	if (!said) { said = 1; printf("battery: first i2c byte, ack=%d\n", ack); }
	scl_low();
	i2c_delay();
	return ack ? 0 : -1;
}

static uint8_t
i2c_read(int ack)
{
	uint8_t byte = 0;

	sda_release();
	for (unsigned bit = 0; bit < 8; bit++) {
		i2c_delay();
		scl_release();
		i2c_delay();
		byte = (uint8_t)(byte << 1 | pin_in(PIN_SDA));
		scl_low();
	}
	if (ack) {
		sda_low();
	} else {
		sda_release();
	}
	i2c_delay();
	scl_release();
	i2c_delay();
	scl_low();
	sda_release();
	return byte;
}

/* One gauge register, big endian as the bq27xxx parts send it; -1 when the gauge does not answer. */
static int
gauge_reg(uint8_t reg, unsigned bytes)
{
	int value = 0;

	static int traced;
	int trace = !traced++;

	if (trace) printf("battery: i2c step 1 start\n");
	i2c_start();
	if (i2c_write((uint8_t)(GAUGE_ADDRESS << 1)) != 0) {
		if (trace) printf("battery: i2c step 2 no ack for the address\n");
		i2c_stop();
		return -1;
	}
	if (trace) printf("battery: i2c step 3 address acked, sending reg\n");
	if (i2c_write(reg) != 0) {
		if (trace) printf("battery: i2c step 4 no ack for the register\n");
		i2c_stop();
		return -1;
	}
	if (trace) printf("battery: i2c step 5 reg acked, repeated start\n");
	i2c_start();                            /* repeated start */
	if (i2c_write((uint8_t)(GAUGE_ADDRESS << 1 | 1)) != 0) {
		if (trace) printf("battery: i2c step 6 no ack for the read\n");
		i2c_stop();
		return -1;
	}
	if (trace) printf("battery: i2c step 7 reading %u bytes\n", bytes);
	for (unsigned i = 0; i < bytes; i++) {
		value = value << 8 | i2c_read(i + 1 < bytes);
		if (trace) printf("battery: i2c step 8 byte %u read\n", i);
	}
	i2c_stop();
	delay_for_interval(2000, NSEC_PER_USEC);        /* the gauge needs a moment between registers */
	if (trace) printf("battery: i2c step 9 stop, value %d\n", value);
	gauge_seen = 1;
	return value;
}

/* The battery as the gauge sees it. False when the gauge does not answer. */
static bool
gauge_sample(struct redwood_battery_state *state)
{
	printf("battery: reading the gauge...\n");
	/* voltage first: it has a value one can check by eye (about 8000 mV for this 2S pack) */
	int mv = gauge_reg(BQ_REG_VOLT, 2);
	int soc = gauge_reg(BQ_REG_SOC, 1);
	int ma = gauge_reg(BQ_REG_CURRENT, 2);
	int t = gauge_reg(BQ_REG_TEMP, 2);
	printf("battery: gauge says mv=%d soc=%d ma=%d t=%d\n", mv, soc, ma, t);

	if (soc < 0 || mv < 0 || soc > 100 || mv > 20000) {
		return false;
	}
	bzero(state, sizeof(*state));
	state->size = sizeof(*state);
	state->percent_hundredths = soc * 100;
	/* This phone's pack is two cells in series: the gauge reports the pack (about 8 V) and iOS
	 * wants one cell's (3.7 V to 4.3 V), so the voltage is halved and the charge is taken as it
	 * is. Reported as a 2S pack elsewhere (the loader's cell_mv()). */
	state->voltage_uv = mv * 1000 / 2;
	if (ma >= 0x8000) {
		ma -= 0x10000;                  /* signed */
	}
	state->current_ua = ma * 1000;
	if (t > 0 && t < 1000) {
		state->temperature_hundredths = (t * 10 - 27315) * 10 / 10;   /* 0.1 K to hundredths of a degree */
	}
	state->present = 1;
	return true;
}

static void
battery_poll(void)
{
	struct loader_battery sample;
	struct redwood_battery_state from_gauge;
	bool loader_ok, charger_present = false, charging = false;

	loader_ok = battery_snapshot(&sample) && sample.magic == LOADER_BATTERY_MAGIC &&
	    sample.version == LOADER_BATTERY_VERSION && sample.size >= sizeof(sample) &&
	    (sample.flags & LOADER_BATTERY_VALID);
	if (loader_ok) {
		charger_present = (sample.flags & LOADER_BATTERY_CHARGER_PRESENT) != 0;
		charging = (sample.flags & LOADER_BATTERY_CHARGING) != 0;
	}

	/* The gauge first: it is the battery's own answer, and what iOS shows. The charger is the
	 * firmware's to know, so its state still comes from the loader's cache. This call is what
	 * tells the power source about the reading (iokit/Kernel/RedwoodBattery.cpp). */
	if (gauge_sample(&from_gauge)) {
		from_gauge.external = charger_present;
		from_gauge.status = charging ? 1 : charger_present ? 3 : 2;
		battery_soc_percent = (from_gauge.percent_hundredths + 50) / 100;
		battery_voltage_mv = from_gauge.voltage_uv / 1000;
		battery_current_ma = from_gauge.current_ua / 1000;
		battery_temperature_c = (from_gauge.temperature_hundredths + 50) / 100;
		battery_present = 1;
		battery_charger_present = from_gauge.external;
		battery_charging = from_gauge.status == 1;
		battery_soc_estimated = 0;
		last_gauge = from_gauge;
		have_last_gauge = true;
		battery_updates++;
		return;
	}

	if (!loader_ok || sample.soc_percent < 0 || sample.soc_percent > 100) {
		battery_failures++;
		if (battery_fake_percent >= 0) {
			struct redwood_battery_state st;

			memset(&st, 0, sizeof(st));
			st.percent_hundredths = battery_fake_percent * 100;
			st.voltage_uv = 3900000;
			st.temperature_hundredths = 2500;
			st.present = 1;
			st.status = 2;              /* POWER_SUPPLY_STATUS_DISCHARGING */
			redwood_battery_report(&st);
			battery_soc_estimated = 1;  /* after the report, which clears it */
		}
		return;
	}
	battery_soc_percent = sample.soc_percent;
	battery_voltage_mv = (sample.flags & LOADER_BATTERY_VOLTAGE_VALID) ? sample.voltage_mv : -1;
	battery_current_ma = sample.current_ma;
	battery_temperature_c = sample.temperature_c;
	battery_present = (sample.flags & LOADER_BATTERY_PRESENT) != 0;
	battery_charger_present = (sample.flags & LOADER_BATTERY_CHARGER_PRESENT) != 0;
	battery_charging = (sample.flags & LOADER_BATTERY_CHARGING) != 0;
	battery_soc_estimated = (sample.flags & LOADER_BATTERY_SOC_ESTIMATED) != 0;
	battery_charger_action = (int)sample.charger_action;
	battery_updates++;
}

/*
 * What the audio DSP's battery manager says (bsd/dev/redwood_adsp.c, with adsp=1 unless battmgr=0):
 * the values that Android shows, from where Android takes them. They are kept here for the sysctls
 * and passed on to the power source that iOS reads (iokit/Kernel/RedwoodBattery.cpp).
 */
static int battery_full_uah, battery_design_uah, battery_cycles;

SYSCTL_INT(_kern_redwood, OID_AUTO, battery_full_uah, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_full_uah, 0, "the battery's full charge as the fuel gauge has learnt it, in uAh (0 if unknown)");
SYSCTL_INT(_kern_redwood, OID_AUTO, battery_design_uah, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_design_uah, 0, "the battery's charge as designed, in uAh (0 if unknown)");
SYSCTL_INT(_kern_redwood, OID_AUTO, battery_cycles, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_cycles, 0, "the battery's charge cycles (0 if unknown)");
SYSCTL_INT(_kern_redwood, OID_AUTO, battery_from_dsp, CTLFLAG_RD | CTLFLAG_LOCKED,
    &battery_source_dsp, 0, "1 when the values come from the audio DSP's battery manager");

extern void RedwoodBatteryReport(const void *state, unsigned size);     /* iokit/Kernel/RedwoodBattery.cpp */

void
redwood_battery_report(const struct redwood_battery_state *b)
{
	int percent = (b->percent_hundredths + 50) / 100;

	battery_soc_percent = percent < 0 ? 0 : percent > 100 ? 100 : percent;
	battery_voltage_mv = b->voltage_uv / 1000;
	battery_current_ma = b->current_ua / 1000;
	battery_temperature_c = (b->temperature_hundredths + 50) / 100;
	battery_present = b->present != 0;
	battery_charger_present = b->external != 0;
	battery_charging = b->status == 1;      /* POWER_SUPPLY_STATUS_CHARGING */
	battery_soc_estimated = 0;
	battery_charger_action = b->status;
	if (b->full_uah > 0) {
		battery_full_uah = b->full_uah;
	}
	if (b->design_uah > 0) {
		battery_design_uah = b->design_uah;
	}
	if (b->cycles > 0) {
		battery_cycles = b->cycles;
	}
	battery_source_dsp = 1;
	battery_updates++;
	RedwoodBatteryReport(b, sizeof(*b));
}

static unsigned report_delay = 6;       /* ticks of 5 s before the power source is first told */

static void
battery_thread(__unused void *parameter, __unused wait_result_t result)
{
	if (!gauge_started) {
		printf("battery: polling thread is running\n");
		gauge_started = true;
	}
	for (unsigned tick = 0;; tick++) {
		battery_poll();
		/* IOKit is not up when this thread starts: the power source is only told about the
		 * readings once the kernel has settled (30 s), or at once with battery_report_now=1. */
		if (have_last_gauge && (tick >= report_delay)) {
			redwood_battery_report(&last_gauge);
			have_last_gauge = false;
		}
		if (tick % 12 == 0) {
			printf("battery: SOC=%d%%%s, V=%d mV, I=%d mA, T=%d C, battery=%d charger=%d charging=%d "
			    "action=%d (%llu reads, %llu failed) pcie=%d\n", battery_soc_percent,
			    battery_soc_estimated ? " (voltage estimate)" : "", battery_voltage_mv,
			    battery_current_ma, battery_temperature_c, battery_present, battery_charger_present,
			    battery_charging, battery_charger_action, battery_updates, battery_failures,
			    redwood_pcie_marker);
		}
		delay_for_interval(5000, NSEC_PER_MSEC);
	}
}

void
redwood_battery_init(void)
{
	uint32_t enabled = 0;
	uint64_t shared_pa = 0;
	vm_offset_t page;
	thread_t thread;

	{
		uint32_t fake = 0;
		if (PE_parse_boot_argn("battery_fake", &fake, sizeof(fake)) && fake <= 100) {
			battery_fake_percent = (int)fake;
			printf("battery: battery_fake=%u: reporting a FIXED %u%% (no loader cache, and the fuel "
			    "gauge is the audio DSP's)\n", fake, fake);
			if (kernel_thread_start(battery_thread, NULL, &thread) == KERN_SUCCESS) thread_deallocate(thread);
			return;
		}
	}
	if (!PE_parse_boot_argn("battery", &enabled, sizeof(enabled)) || !enabled) return;
	{
		uint32_t now = 0;

		if (PE_parse_boot_argn("battery_report_now", &now, sizeof(now)) && now != 0) {
			report_delay = 0;       /* for testing: report on the first tick */
		}
	}
	if (!PE_parse_boot_argn("battery_shared_pa", &shared_pa, sizeof(shared_pa)) || shared_pa == 0) {
		printf("battery: xnuloader did not provide battery_shared_pa\n");
		return;
	}
	page = ml_io_map((vm_offset_t)(shared_pa & ~(LOADER_PAGE_SIZE - 1)), LOADER_PAGE_SIZE);
	shared_battery = (volatile struct loader_battery *)(page + (shared_pa & (LOADER_PAGE_SIZE - 1)));
	if (shared_battery->magic != LOADER_BATTERY_MAGIC || shared_battery->version != LOADER_BATTERY_VERSION ||
	    shared_battery->size < sizeof(struct loader_battery)) {
		printf("battery: bad xnuloader cache at %#llx (magic %#llx version %u size %u)\n", shared_pa,
		    shared_battery->magic, shared_battery->version, shared_battery->size);
		return;
	}
	printf("battery: Qualcomm UEFI cache at pa %#llx; polling every 5 seconds\n", shared_pa);
	/* The fuel gauge's bus, bit-banged: the i2c@880000 controller belongs to no driver here. */
	tlmm = (volatile uint32_t *)ml_io_map_unmappable(TLMM_PHYS, TLMM_SIZE, VM_WIMG_WCOMB);
	if (tlmm != NULL) {
		pin_cfg_write(PIN_SDA, CFG_FUNC_GPIO | CFG_DRIVE_2MA | CFG_PULL_UP);
		pin_cfg_write(PIN_SCL, CFG_FUNC_GPIO | CFG_DRIVE_2MA | CFG_PULL_UP);
		delay_for_interval(1000, NSEC_PER_MSEC);        /* the pins settle */
		printf("battery: the fuel gauge's bus is ready (gpio%d and gpio%d, bq27541 at 0x55)\n", PIN_SDA, PIN_SCL);
	} else {
		printf("battery: the pin controller at %#lx cannot be mapped\n", TLMM_PHYS);
	}
	if (kernel_thread_start(battery_thread, NULL, &thread) == KERN_SUCCESS) thread_deallocate(thread);
}
