#!/bin/bash
# Put the Ace 5 drivers of the 16.5 port into the iOS 26 tree, in place of the K90 ones.
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=${1:-upstream}
SRC=$(ls -d "$ROOT"/xnu-src/xnu-12377.121.6 2>/dev/null || true)
[ -n "$SRC" ] || { echo "drivers.sh: no xnu-12377 source under $ROOT/xnu-src" >&2; exit 1; }
D=$HERE/drivers
cp -R "$D/bsd/dev/." "$SRC/bsd/dev/"
cp -R "$D/bsd/sys/." "$SRC/bsd/sys/" 2>/dev/null || true
mkdir -p "$SRC/iokit/Kernel"
cp -R "$D/iokit/Kernel/." "$SRC/iokit/Kernel/" 2>/dev/null || true

python3 - "$SRC" <<'PY'
import pathlib, re, sys
root = pathlib.Path(sys.argv[1])

# 1. the K90 drivers out of bsd/conf/files, the Ace 5 ones in
conf = root/'bsd/conf/files'
s = conf.read_text()
kept = []
for line in s.splitlines(True):
    if 'bsd/dev/annibale/' in line or 'bsd/dev/adreno8/' in line:
        continue
    kept.append(line)
s = ''.join(kept)
if 'bsd/dev/redwood_ufs.c' not in s:
    s += """
bsd/dev/redwood_ufs.c		standard
bsd/dev/redwood_ufshc.c		standard
bsd/dev/redwood_input.c		standard
bsd/dev/redwood_goodix.c	standard
bsd/dev/redwood_buttons.c	standard
bsd/dev/redwood_battery.c	standard
bsd/dev/redwood_cpufreq.c	standard
bsd/dev/redwood_audio.c		standard
bsd/dev/redwood_virtio_sound.c	standard
bsd/dev/redwood_sound.c		standard
bsd/dev/redwood_speaker.c	standard
bsd/dev/redwood_mic.c		standard
bsd/dev/redwood_guard.c		standard
bsd/dev/redwood_haptic.c	standard
bsd/dev/redwood_camera.c	standard
bsd/dev/redwood_adsp.c		standard
bsd/dev/redwood_image.c		standard
bsd/dev/redwood_virtio_blk.c	standard
bsd/dev/redwood_sparse.c	standard
bsd/dev/redwood_apfs_check.c	optional apfs
bsd/dev/redwood_qmi.c		standard
bsd/dev/redwood_wlfw.c		standard
bsd/dev/redwood_net.c		standard
bsd/dev/redwood_virtio_net.c	standard
bsd/dev/redwood_apple80211.c	standard
bsd/dev/redwood_lx.c		standard
bsd/dev/redwood_sta.c		standard
bsd/dev/redwood_wifi.c		standard
"""
conf.write_text(s)
print('conf/files: annibale out, redwood in')

# 2. the boot time init calls: redwood instead of annibale
bi = root/'bsd/kern/bsd_init.c'
t = bi.read_text()
pairs = [
    ('annibale_input_init();', 'redwood_input_init();'),
    ('annibale_audio_init();', 'redwood_audio_init();'),
    ('annibale_virtio_blk_init();', 'redwood_virtio_blk_init();'),
    ('annibale_sparse_init();', 'redwood_sparse_init();'),
    ('annibale_apfs_check_init();', 'redwood_apfs_check_init();'),
]
for a, b in pairs:
    t = t.replace(a, b)
t = t.replace('#include <sys/annibale_input.h>', '#include <sys/redwood_input.h>')
bi.write_text(t)
print('bsd_init: redwood inits')
PY
