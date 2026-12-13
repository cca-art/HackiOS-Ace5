#!/bin/bash
# Put this device into an upstream xnu-12377 tree: profile, platform block, and a loader that
# recognises it. Called with the tree's root as $1 (default: upstream/).
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=${1:-upstream}
cp "$HERE/giulia.conf" "$ROOT/common/devices/giulia.conf"
python3 - "$ROOT" "$HERE/giulia.platform.c" <<'PY'
import pathlib, sys
root, platform_c = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]).read_text()
h = root/'xnuloader/platform_private.h'
s = h.read_text()
if 'platform_giulia' not in s:
    anchor = 'static const struct platform *const platforms[] = {'
    s = s.replace(anchor, platform_c + '\n' + anchor)
    s = s.replace('\t&platform_annibale,\n', '\t&platform_annibale,\n\t&platform_giulia,\n')
    h.write_text(s)
    print('platform: platform_giulia added')
else:
    print('platform: already there')
PY
# The loader lends the iOS 26 kernel a darwin partition out of a window of the phone's userdata
# (ufs_darwin_lba=/ufs_darwin_blocks=), since the Ace 5's GPT has none and is left alone.
if [ -s "$HERE/loader-window.patch" ]; then
	(cd "$ROOT" && git apply --whitespace=nowarn "$HERE/loader-window.patch") && \
		echo "loader: darwin window support"
fi
