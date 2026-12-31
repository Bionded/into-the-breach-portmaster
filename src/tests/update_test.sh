#!/bin/bash
# An update of the release 1.2.93: game files, saves and settings stay, nothing confusing is left behind. usage: update_test.sh
# OLD=<zip of 1.2.93> and NEW=<zip of now>: with the real packages. Without them the files that matter are made up.
# In the game's place runs a small program with the port's settings.c. Needs gcc.
HERE=$(cd "$(dirname "$0")" && pwd) || exit 1
PORT=$HERE/../../intothebreach; W=$(mktemp -d) || exit 1; trap 'rm -rf "$W"' EXIT; bad=0
sleep() { :; }; export -f sleep
P=$W/roms/ports; G=$P/intothebreach; S="$G/conf/Library/Application Support/IntoTheBreach"
is() { if [ "$2" = "$3" ]; then echo "ok: $1"; else echo "FAILED: $1: got: $2"; echo "expected: $3"; bad=1; fi; }
unpack() { python3 -I -m zipfile -e "$1" "$P"; } # like PortMaster: over what is there, nothing is removed

cat >"$W/game.c" <<'EOF'
#include <stdio.h>
#include "settings.h"
int main(void)
{
	settings_load(); settings_game();
	printf("GAME: fps %d, swapped %d, sticks %d\n", settings.fps, settings.swapped, settings_has_sticks());
}
EOF
${CC:-gcc} -Wall -I"$HERE/.." -o "$W/game" "$W/game.c" "$HERE/../settings.c" || exit 1

mkdir -p "$W/xdg/PortMaster"; : >"$W/xdg/PortMaster/libgl_default.txt"
cat >"$W/xdg/PortMaster/control.txt" <<EOF
directory="${W#/}/roms"; CFW_NAME=knulli; ESUDO=; GPTOKEYB2=true; ANALOG_STICKS=\${FOUND_STICKS:-2}
get_controls() { sdl_controllerconfig=0,pad,a:b0,b:b1,; }
pm_message() { : PortMasterDialog; echo "MESSAGE: \$1"; }
pm_platform_helper() { :; }
pm_finish() { :; }
EOF
start() {
	cp "$W/game" "$G/itb.aarch64"
	printf '#!/bin/bash\n[ "$1" = r2 ] && { read -r; exit 1; }\necho "SCREEN"\n' >"$G/itb_settings"
	OUT=$(XDG_DATA_HOME="$W/xdg" timeout 20 bash "$P/Into the Breach.sh" 2>&1)
}
update() { # <confirm_button of 1.2.93> <dpad_pointer of 1.2.93> <one tile per press in the game>
	rm -rf "$W/roms"; mkdir -p "$P"
	if [ -n "$OLD" ]; then unpack "$OLD"; else mkdir -p "$G/gamedata"; echo old >"$G/intothebreach.md"; fi
	mkdir -p "$S/profile_Me"; echo run >"$S/profile_Me/saveData.lua"; echo x >"$G/conf/settings_screen_shown"; echo x >"$G/conf/gamecontrollerdb.txt"
	printf 'Settings = {\n["language"] = 3, \n["dpad_select"] = %s, }\n' "$3" >"$S/settings.lua"; echo "Running Game" >"$S/log.txt"
	printf '# mine\nfps=30\nconfirm_button=%s\ndpad_pointer=%s\npointer_speed=2\n' "$1" "$2" >"$G/conf/port_settings.txt"
	local a="$G/gamedata/Into the Breach.app/Contents" f; mkdir -p "$a/MacOS" "$a/Resources" "$a/Frameworks"
	for f in "MacOS/Into the Breach" Frameworks/libfmod.dylib Frameworks/libfmodstudio.dylib; do printf '\xcf\xfa\xed\xfe\x0c\x00\x00\x01' >"$a/$f"; done; echo x >"$a/Resources/resource.dat"
	GAME=$(files)
	if [ -n "$NEW" ]; then unpack "$NEW"; else cp "$PORT/Into the Breach.sh" "$P/"; cp -r "$PORT/intothebreach/." "$G/"; cp "$PORT/README.md" "$G/"; cp "$HERE/../dylib_map.conf" "$G/"; fi
	start
}
files() { (cd "$G/gamedata" && find . -type f ! -name 'PUT_*' -exec sha256sum {} + | sort); }
line() { grep "^$1=" "$G/conf/port_settings.txt"; }

while read -r confirm dpad tile sticks has after found; do
	export FOUND_STICKS=$found
	update "$confirm" "$dpad" "$tile"; n="confirm_button=$confirm, dpad_pointer=$dpad, tiles $tile, $found sticks found"
	is "$n: the game starts with the settings" "$(grep ^GAME <<<"$OUT")" "GAME: fps 30, swapped 0, sticks $has"
	is "$n: in the file" "$(line confirm_button) $(line sticks) $(line dpad_pointer)" "confirm_button=standard sticks=$sticks "
	is "$n: the others stay" "$(head -2 "$G/conf/port_settings.txt" | xargs) $(line pointer_speed)" "# mine fps=30 pointer_speed=2"
	is "$n: the settings screen opens" "$(grep -c ^SCREEN <<<"$OUT")" 1
	is "$n: the save stays" "$(cat "$S/profile_Me/saveData.lua")" run
	is "$n: the game's settings stay" "$(xargs <"$S/settings.lua")" "Settings = { [language] = 3, [dpad_select] = $after, }"
	is "$n: the game files stay" "$(files)" "$GAME"
	is "$n: one README, no files of 1.2.93" "$(cd "$G" && ls README.md intothebreach.md conf/settings_screen_shown conf/gamecontrollerdb.txt 2>/dev/null | xargs)" README.md
	start; is "$n: the next start has no screen" "$(grep -c ^SCREEN <<<"$OUT")" 0
done <<'EOF'
right on 1 off 0 1 2
right on 0 off 0 1 2
bottom off 0 on 1 0 2
bottom off 1 on 1 1 2
bottom off 1 on 1 0 0
auto auto 1 auto 1 1 2
auto auto 1 auto 0 1 0
EOF
exit $bad
