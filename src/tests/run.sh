#!/bin/bash
# Runs all tests that need neither a device nor the game: about a minute. usage: run.sh
# Needs gcc, stb_truetype.h (folder: STB) and the DejaVu fonts (folder: FONTS); on Debian and Ubuntu the packages libstb-dev
# and fonts-dejavu-extra. busybox is optional: with it check_game is tested with its tools too.
# NO_SKIP=1: a test that cannot run is a failure.
cd "$(dirname "$0")" || exit 1
STB=${STB:-/usr/include/stb} FONTS=${FONTS:-/usr/share/fonts/truetype/dejavu}
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; bad=0
CC="${CC:-gcc} -O2 -Wall -Wextra -Werror"
skip() { echo "skipped: $1"; [ -z "$NO_SKIP" ] || bad=1; }
start() { local name=$1; shift; ("$@" >"$W/$name.out" 2>&1; echo $? >"$W/$name.rc") & }

for t in fonts init pace scale settings sound; do
	$CC -D${t^^}_TEST -o "$W/$t" ${t}_test.c && start $t "$W/$t" || bad=1
done
if [ -f "$STB/stb_truetype.h" ] && [ -f "$FONTS/DejaVuSansCondensed.ttf" ]; then
	$CC -DSCREEN_TEST -DSCALE_TEST -I"$STB" -o "$W/screen" screen_test.c ../settings.c ../scale.c -lm && start screen "$W/screen" "$FONTS" || bad=1
else skip "the settings screen: no stb_truetype.h in $STB or no DejaVu fonts in $FONTS"; fi
command -v busybox >/dev/null || skip "BusyBox' tools: there is no busybox"
$CC -DINPUT_TEST -DSETTINGS_TEST -o "$W/input" input_test.c ../settings.c && start input "$W/input" || bad=1
for t in check_game launcher restore_save update; do start $t bash ${t}_test.sh; done
wait
for f in "$W"/*.rc; do
	t=$(basename "$f" .rc)
	if [ "$(cat "$f")" = 0 ]; then echo "ok: $t"; else echo "FAILED: $t"; cat "$W/$t.out"; bad=1; fi
done
exit $bad
