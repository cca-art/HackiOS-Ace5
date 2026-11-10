# Ace 5 (giulia) hardware buttons: power, volume up, volume down

How the three keys of the OnePlus Ace 5 are read, how they reach iOS, and what had to be
learned about its power-management ICs to read them. Written so that the next person who
changes something here — another key, another board, or the interrupt path — starts from the
numbers and the failures instead of from the beginning.

The driver is `xnu/files/bsd/dev/redwood_buttons.c`; the events leave it through
`/dev/redwood-touch` (`xnu/files/bsd/sys/redwood_input.h`).

## Status

| Key | Read | Reaches backboardd | Visible in iOS |
| --- | --- | --- | --- |
| Power (side button) | yes | yes, `page:0xC usage:0x30` | yes: lock / unlock |
| Volume down | yes | yes, `page:0xC usage:0xEA` (`VolumeDecrement`) | not yet: needs the audio stack |
| Volume up | yes | yes, `page:0xC usage:0xE9` (`VolumeIncrement`) | not yet: needs the audio stack |

The volume keys deliver their HID events; the volume HUD does not appear because the audio
subsystem is not ported yet (`com.apple.audio.AudioSession` fails to look up, see the log). Once
audio exists the HUD follows without any change here.

## The path a press takes

```
PMIC (PON block or GPIO)  ──SPMI──▶  PMIC arbiter  ──MMIO──▶  redwood_buttons.c
                                                                    │  redwood_touch_post()
                                                                    ▼
                                                   /dev/redwood-touch (touch + button records)
                                                                    │
                                                                    ▼
                          userland/src/inject.c  (inside backboardd)
                                IOHIDEventCreateKeyboardEvent(page, usage)
                                                                    │
                                                                    ▼
                                     backboardd  [Button] … down / up
```

The button records carry `REDWOOD_BUTTON_LOCK` (1, the side button), `REDWOOD_BUTTON_VOLUME_UP`
(2) and `REDWOOD_BUTTON_VOLUME_DOWN` (3); `inject.c` maps them to HID usage page `0x0c` usages
`0x30`, `0xe9`, `0xea`.

## The hardware

One SPMI bus, driven by the SoC's **PMIC arbiter**. Two PMICs answer on it:

| PMIC | slave (SID) | what is on it |
| --- | --- | --- |
| PMK8550 | 0 | the **PON** block (`pwrkey`, `resin`) at 0x1300, GPIOs at 0xb800 |
| PM8550 | 1 | GPIOs at 0x8800 — **GPIO6 is the volume-up key** |
| PM8550, PMK8550 | 12, 13 | additional instances, not used by the keys |

The device tree says where each key is (`giulia.dtb`):

```
gpio-keys {
    vol_up {
        label = "volume_up";
        gpios = <&pm8550_gpios 6 GPIO_ACTIVE_LOW>;   /* PM8550, GPIO6, active low */
    };
};
.../remoteproc-adsp@03000000/…                  /* not used here */
pon_hlos@1300 { compatible = "qcom,pm8998-pon"; ... }   /* inside qcom,pmk8550@0 */
```

`GPIO_ACTIVE_LOW` means the pin is high at rest and pulled to ground while the key is held:
it needs a **pull-up**, which the PMIC does *not* have on by default (see pitfall 3).

### The arbiter, version 7 (SM8650)

The arbiter is a table of channels: each channel names a peripheral by its **PPID**
(`slave << 8 | peripheral`) and says which system may write through it. Moving bytes is done
through the "observer" channels (reads) or the "chnls" channels (writes).

| What | Address (giulia) | Notes |
| --- | --- | --- |
| `core` | `0x0c400000` | version, features, the mapping table |
| `cnfg` | `0x0c42d000` | which system owns a channel |
| `obsrvr` | `0x0c440000` | read channels |
| `chnls` | `0x0c500000` | write channels |

Version 7 moved the tables relative to version 5 (Linux `drivers/spmi/spmi-pmic-arb.c`):

| Table | v5 | v7 |
| --- | --- | --- |
| mapping (PPID per APID) | `core + 0x900 + 4n` | `core + 0x2000 + 4n` |
| ownership | `cnfg + 0x700 + 4n` | `cnfg + 0 + 4n` |
| observer channel | `obsrvr + 0x10000·ee + 0x80·apid` | `obsrvr + 0x8000·ee + 0x20·apid` |
| write channel | `chnls + 0x10000·apid` | `chnls + 0x1000·apid` |

The mapping entry holds `PPID` in `[19:8]` and the "interrupts go to the owner" bit at `[24]`.

**The APIDs are split between two SPMI buses on v7**: `core + 0x4` is the count of the first
bus, `core + 0x8` that of the second, and the second bus's APIDs begin where the first ends.
The PM8550 lives on the **second** bus — scanning only the first bus finds the PMK8550's PON and
nothing else (pitfall 1).

A transfer is a command word written to `channel + 0x00`, polled until `channel + 0x08` says
done, with the payload in `channel + 0x18` (`DATA0`) and `+0x1c` (`DATA1`):

| | read | write |
| --- | --- | --- |
| command | `(1 << 27) \| reg << 4 \| (count - 1)` | `(0 << 27) \| reg << 4 \| (count - 1)` |
| data | read `DATA0`/`DATA1` | write `channel + 0x10` (`WDATA0`) first |

Reads take some tens of microseconds; the driver's minute summary reports what they really take
(8 µs on this phone).

### Register layouts

**PON block** (peripheral `0x13` on slave 0, registers at `0x1300`):

| register | meaning |
| --- | --- |
| `0x1304` | type `0x01`, subtype `0x09` (HLOS) |
| `0x1310` | status: bit 7 `KPDPWR` (power), bit 6 `RESIN` (volume down), 1 = held |
| `0x1311`..`0x1319` | interrupt setup (type, polarity high/low, enable, latched, pending) |

**GPIO** (peripheral `0x8d` on slave 1 for GPIO6): a pin's registers are the same few offsets
inside **its own peripheral**, not inside the block:

| register | meaning | value used |
| --- | --- | --- |
| `0x10` | status, **bit 0 = this pin's level** | |
| `0x40` | mode `[1:0]`: 0 input, 1 output, 2 both, 3 analog | `0` (input) |
| `0x41` | supply (`power-source` in the device tree) | `1` |
| `0x42` | pull `[2:0]`: 0..3 up, 4 down, 5 none | `0` (30 µA up) |
| `0x46` | enable `[7]` | `0x80` |

The GPIO type/subtype pair is `0x10` / `0x13` (MV) on this board; the driver accepts `0x10..0x13`
because one layout covers them.

## The driver

`redwood_buttons_init()` starts one kernel thread; the thread runs five steps, each printing what
it is about to do before doing it, so that a boot log alone says where a failure happened.

| step | what it does |
| --- | --- |
| 1 | maps the arbiter (trying the giulia addresses, then the POCO ones) and reads its version and channel counts |
| 2 | looks up the two peripherals' channels in the mapping table, and picks the giulia peripherals when the arbiter is v7 |
| 3 | reads the two peripherals' type/subtype and checks they are what they were taken for |
| 4 | reads the PON status and the GPIO's configuration; enables the pin's pull-up when asked (`buttons_pullup=1`) |
| 5 | polls every 16 ms, logs each press and release, and prints a summary once a minute |

Polling is two SPMI reads per tick. Interrupts would be possible (`periph_irq` of the arbiter,
or the per-channel enable/status registers in `chnls`), but each peripheral must also be told to
raise them — those are writes to the PMIC — and this system never sleeps, so the only gain would
be wake-from-sleep. The comment at the end of the file records what that would take.

### Boot arguments

| argument | effect |
| --- | --- |
| `buttons=1` | run the driver (defaults to on when `touchscreen=1`) |
| `buttons_steps=N` | perform steps 1..N and stop (1..5); for bring-up |
| `buttons_pullup=1` | allow the four writes that configure the key's pin (mode, supply, pull, enable) |
| `buttons_scan=1` | print both PMICs' GPIO status bytes once a second for 120 s, to find which pin a key moves |

### Log lines to look for

```
buttons: no arbiter at 0xc440000 (read 0x8000100); trying 0xc400000
buttons: PMIC arbiter version 0x70010000, 896 channels
buttons: the second SPMI bus has …
buttons: channel 533 is the PMK8550's power-on block (0x1001300); written by system 0 …
buttons: channel 559 is GPIO6 of the PM8550 (0x1018d00); written by system 0 …
buttons: the PMK8550's power-on block says type 0x1, subtype 0x9 (the read took 8 us)
buttons: GPIO6 of the PM8550 says type 0x10, subtype 0x13 (the read took 8 us)
buttons: power-on block: status 0x18 (power released, volume down released); interrupts: …
buttons: volume up's pin: mode 0 (input), supply 1, pull 0 (up), enabled; …; level high (released)
buttons: power PRESSED at … s (… UTC)
buttons: power released at … s (… UTC), after 118 ms
buttons: so far 2 presses of power, 1 of volume up, 18 of volume down; …
```

## Pitfalls, each with what it looked like

**1. The PM8550 is on the second APID group.** Symptom: `no channel of the arbiter is GPIO6 of
the PM8550`. Cause: on arbiter v7 the APIDs are split over two SPMI buses and only the first
bus's count (`core + 0x4`) was read. Fix: add the second bus's count (`core + 0x8`) to the
number of channels to scan.

**2. A GPIO pin is its own peripheral.** Symptom: the pin's registers read as all zero, or the
level never changes although the pull-up was written. Cause: `pinctrl@8800` is the block; the pin
is a peripheral of its own at `base + pin - 1` — GPIO6 of the PM8550 is `0x88 + 5 = 0x8d`
(PPID `0x18d`). Fix: address the pin's peripheral, then use the same offsets (`0x40`, `0x41`,
`0x42`, `0x46`, `0x10`). Reading the *block* returns pin 0's registers.

**3. The pin comes up disabled and without a pull.** Symptom: `mode 0 (input), supply 0, pull 0
(up), DISABLED`, level always low, no press ever seen. Cause: Android's pinctrl driver applies the
device tree's `key_vol_up_default` (input-enable, bias-pull-up, power-source 1) at boot; nothing
in this OS does. Fix: `buttons_pullup=1` writes the four registers listed above. The PMIC keeps
them, so later boots find the pin already configured.

**4. The pull values are not "0 = up" everywhere.** On the PM7325, 0..3 are pull-up strengths,
4 is pull-down and 5 none; another family can lay them out differently. Symptom when a wrong
value is written: the level stays low. Fix: the driver calibrates — it writes 0..5, reads the
level after each, keeps the first that reads high, and **writes that one back** (the loop leaves
the last value it tried written, which is `none` — an early version did exactly that and the pin
read low afterwards).

**5. The default peripherals are the POCO's.** `pon.id = 0x013`, `pin.id = 0x18d` used to mean
the PMK8350 and the PM7325. On giulia the same numbers now name the PMK8550's PON and the
PM8550's GPIO6; the names are updated when the arbiter turns out to be v7 so that the log does
not mislead.

**6. `xnu/files/` is copied into the build tree only once.** `xnu/apply.sh` copies the changed
files into `xnu-src/xnu-<version>/`; editing `xnu/files/...` afterwards and rebuilding does
nothing. Symptom: a 30-second rebuild that produces a byte-identical kernel. Fix: copy the file
into the tree (or re-run `apply.sh`) before building.

**7. A log spammer hides every later line.** `hakios-drm` printed one line per failed selector
per frame; the kernel's log ring kept the last few hundred kilobytes of that and nothing else, so
no press could ever be seen after the first seconds. Fix: print each failing selector once
(`hakios.drm.c`), which is worth keeping for every future bring-up.

**8. The early boot log is not always there.** The loader composes the log from the running
kernel (`oem log` while it runs); lines printed before its ring fills may have been pushed out.
A press that is expected but missing from the log may still have happened — look for the minute
summary (`so far N presses`), or press again after the system has settled.

## Rebuilding and testing

```sh
# The kernel (incremental: ~30 s)
cd HackiOS-Ace5
bash xnu-build.sh -j8 build
cp xnu-src/xnu-8796.121.2/BUILD/obj/DEVELOPMENT_ARM64_BCM2837/mach.development.bcm2837 \
   out/giulia-kernel/mach.ace5-buttons

# A payload whose command line asks for the driver
KERNEL=$PWD/out/giulia-kernel/mach.ace5-buttons ROOT=local/root-m2v.apfs \
  bash tools/ace5/mk_payload.sh run-buttons.bin \
  metal_m2v=1 camtl=1 cpus=8 battery=1 buttons=1 buttons_pullup=1
```

On the phone, once the loader is up, a new payload is only three commands (~45 s):

```sh
fastboot -s xnuloader oem stop
fastboot -s xnuloader stage run-buttons.bin
fastboot -s xnuloader oem run
sleep 40
fastboot -s xnuloader oem log && fastboot -s xnuloader get_staged log.txt
grep '^buttons' log.txt
```

Bring-up on a board where the keys are unknown, in the order that worked here:

1. `buttons_steps=1` — does the arbiter answer, and at which of the two address sets?
2. `buttons_steps=2` — which channels hold the two peripherals? If a key is missing, the PPID
   is wrong: the device tree's `gpio-keys` gives the PMIC (by phandle) and the pin; PPID is
   `slave << 8 | (block_base + pin - 1)`.
3. `buttons_steps=3` — is each peripheral the right type? (PON: `0x01`/`0x09`; GPIO: `0x10`/`0x10..0x13`.)
4. `buttons_steps=4` — what does the pin look like, and what does its level do while a key is
   held? `buttons_pullup=1` writes the four configuration registers if they are missing, and
   prints `pull N reads back M, level high/low` for each value it tries.
5. `buttons_steps=5` with `buttons_scan=1` if a key is still silent: the per-pin status bytes say
   which pin actually moves.

## Files

| file | what it holds |
| --- | --- |
| `xnu/files/bsd/dev/redwood_buttons.c` | the driver |
| `xnu/files/bsd/sys/redwood_input.h` | the records `/dev/redwood-touch` carries |
| `xnu/files/bsd/dev/redwood_input.c` | the device and the ring the driver posts into |
| `userland/src/inject.c` | the records to HID events, inside backboardd |
| `userland/src/rwtouch.c` | a test tool that injects records as if a key had been pressed |
