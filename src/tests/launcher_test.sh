#!/bin/bash
# Runs the port's launcher against a stand-in PortMaster with made-up game files. usage: launcher_test.sh   (no game files needed)
PORT=$(cd "$(dirname "$0")/../../intothebreach" && pwd); W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; bad=0
export ITB_MODEL=/dev/null; sleep() { :; }; export -f sleep # the launcher leaves its messages on the screen for 15 s

run() { # <CFW_NAME> <analog sticks> <game: none|untested> [language of the settings] [log of the last start] [what the game does]
	# env: MAPPING=<the firmware's>, CONFIRM=<lines of port_settings.txt>, DB=<the firmware's mapping file>, CUSTOM=<ROCKNIX's custom layout>; sets OUT, RC, SETTINGS, LOG
	# SEEN=1: the settings screen was shown before. R2=<early|late>: held, the watcher ends at once or when asked. SCREEN=<what the screen does>, none: no such program
	rm -rf "$W/r"; mkdir -p "$W/r/xdg/PortMaster" "$W/r/roms/ports"
	sed "s|/var/run/ports_xbox_layout.flag|$W/xbox_layout|" "$PORT/Into the Breach.sh" >"$W/r/roms/ports/Into the Breach.sh"; cp -r "$PORT/intothebreach" "$W/r/roms/ports/"
	local g="$W/r/roms/ports/intothebreach" f
	cp "$(dirname "$PORT")/src/dylib_map.conf" "$g/"
	cat >"$W/r/xdg/PortMaster/control.txt" <<E
directory="${W#/}/r/roms"; CFW_NAME=$1; ESUDO=; GPTOKEYB2=true; ANALOG_STICKS=$2
export SDL_GAMECONTROLLERCONFIG_FILE="$DB"
get_controls() { sdl_controllerconfig="${MAPPING:-0,pad,a:b0,b:b1,x:b2,y:b3,guide:b8,start:b7,}"; }
pm_message() { ${OLD_PM:-: PortMasterDialog}; echo "MESSAGE: \$1"; }
pm_platform_helper() { :; }
pm_finish() { :; }
E
	: >"$W/r/xdg/PortMaster/libgl_default.txt"
	if [ "$3" = untested ]; then
		local a="$g/gamedata/a & b/Into the Breach.app/Contents"; mkdir -p "$a/MacOS" "$a/Resources" "$a/Frameworks"
		printf '\xcf\xfa\xed\xfe\x0c\x00\x00\x01' >"$a/MacOS/Into the Breach"
		echo x >"$a/Resources/resource.dat"; for f in libfmod libfmodstudio; do printf '\xcf\xfa\xed\xfe\x0c\x00\x00\x01' >"$a/Frameworks/$f.dylib"; done
	fi
	local d="$g/conf/Library/Application Support/IntoTheBreach"; mkdir -p "$d"
	[ -z "$4" ] || printf 'Settings = {\n["language"] = %s, \n["large_font"] = 0, }\n' "$4" >"$d/settings.lua"
	[ -z "$5" ] || echo "$5" >"$d/log.txt"
	[ -z "$CONFIRM" ] || printf "$CONFIRM\n" >"$g/conf/port_settings.txt"
	[ -z "$CUSTOM" ] || { mkdir "$W/r/xdg/PortMaster/controller_layout"; echo "$CUSTOM" >"$W/r/xdg/PortMaster/controller_layout/custom_layout.txt"; }
	printf '#!/bin/sh\necho "GAME: $*"; echo "PAD: $SDL_GAMECONTROLLERCONFIG"; echo "CURSOR: $ITB_DPAD_CURSOR"; echo "FILE:"; cat "$SDL_GAMECONTROLLERCONFIG_FILE"\n' >"$g/itb.aarch64"
	echo "$6" >>"$g/itb.aarch64"
	cat >"$g/itb_settings" <<E
#!/bin/bash
if [ "\$1" = r2 ]; then [ "$R2" = early ] && exit 0; read -r; [ "$R2" = late ]; exit; fi
if [ "\$1" = message ]; then echo "SHOWN \$3 s: \$2"; [ "$OLD_PM" != "fails=1" ]; exit; fi
echo "SCREEN: \$SDL_GAMECONTROLLERCONFIG"; echo "SCREEN DB: \$(cat "\$SDL_GAMECONTROLLERCONFIG_FILE")"; echo "SYSTEM: \$ITB_SYSTEM_CONFIRM"
$SCREEN
E
	[ "$SCREEN" != none ] || rm "$g/itb_settings"
	: >"$g/check_game.sh" # left over from an older package
	[ -z "$SEEN" ] || echo x >"$g/conf/settings_screen_shown"
	OUT=$(XDG_DATA_HOME="$W/r/xdg" timeout 20 bash "$W/r/roms/ports/Into the Breach.sh" 2>&1); RC=$?
	SETTINGS=$(cat "$g/conf/Library/Application Support/IntoTheBreach/settings.lua" 2>/dev/null)
	LOG=$(cat "$d/log.txt" 2>/dev/null || echo none)
}
hasnt() { # <name> <text> <part>
	if [[ $2 == *"$3"* ]]; then echo "FAILED: $1: '$3' in: $2"; bad=1; else echo "ok: $1"; fi
}
has() { # <name> <text> <part>
	if [[ $2 == *"$3"* ]]; then echo "ok: $1"; else echo "FAILED: $1: '$3' not in: $2"; bad=1; fi
}

run knulli 0 none
hasnt "no game files: no settings screen" "$OUT" "SCREEN"
has "no game files: exit 1" "rc=$RC" "rc=1"; has "no game files: message" "$OUT" "MESSAGE: The game files are missing"
run knulli 0 untested
has "untested version: warns" "$OUT" "MESSAGE: This is not the tested version"; has "untested version: starts" "$OUT" "GAME: ./gamedata/a & b/"
has "KNULLI without sticks: menu button" "$OUT" "PAD: 0,pad,a:b0,b:b1,x:b2,y:b3,rightstick:b8,"
has "without sticks: D-pad pointer" "$OUT" "CURSOR: 1"; has "first start: large font" "$SETTINGS" '["large_font"] = 1'
has "first start: one tile per press" "$SETTINGS" '["dpad_select"] = 1'
run muOS 2 untested
has "other firmware with sticks: mapping unchanged" "$OUT" "PAD: 0,pad,a:b0,b:b1,x:b2,y:b3,guide:b8,"
if [[ $SETTINGS == *dpad_select* ]]; then echo "FAILED: with sticks: dpad_select set"; bad=1; else echo "ok: with sticks: no dpad_select"; fi
run muOS 2 untested 11 "Resource Preload"
has "start failed in Korean: message" "$OUT" "MESSAGE: The game closed before reaching the menu"; has "start failed in Korean: English" "$SETTINGS" '["language"] = 0,'
has "start failed in Korean: starts" "$OUT" "GAME: "; has "log emptied before the start" "[$LOG]" "[]"
run muOS 2 untested 11 "Running Game"
has "Korean came to the menu: stays" "$SETTINGS" '["language"] = 11,'
if [[ $OUT == *"MESSAGE: The last"* ]]; then echo "FAILED: message after a good start"; bad=1; else echo "ok: Korean came to the menu: no message"; fi
run muOS 2 untested 0 "Resource Preload"
if [[ $OUT == *"MESSAGE: The last"* ]]; then echo "FAILED: message in English"; bad=1; else echo "ok: start failed in English: no message"; fi
run muOS 2 untested 1 "Resource Preload"
has "1 is English too: stays" "$SETTINGS" '["language"] = 1,'
run muOS 2 untested 11
has "no log of a last start: stays" "$SETTINGS" '["language"] = 11,'
run muOS 2 untested 11 "" 'pkill -f "bash ./itb_exit"; exec tail -f /dev/null'
has "player leaves while loading: not a failed start" "[$LOG]" "[none]"

# confirm_button: the same button on every firmware, in both positions of its own switch. auto never changes the mapping.
confirm() { # <name> <CFW_NAME> <setting> <mapping expected>
	CONFIRM="$3" run "$2" 2 untested; has "$1, $3" "$OUT" "PAD: $4"
}
lower=0,pad,a:b0,b:b1,x:b2,y:b3, printed=0,pad,b:b0,a:b1,y:b2,x:b3, # b0 is the lower button, b1 the right one
MAPPING=$lower
confirm KNULLI knulli confirm_button=auto "$lower"
confirm KNULLI knulli confirm_button=bottom "$lower"
confirm KNULLI knulli confirm_button=right "$printed"
# KNULLI's setting xbox_layout for ports: its mapping then has A on the right, and a flag file says so. Only KNULLI has that file.
: >"$W/xbox_layout"; MAPPING=$printed
confirm "KNULLI xbox_layout" knulli confirm_button=auto "$printed"; has "KNULLI xbox_layout: told what automatic is" "$OUT" "SYSTEM: right"
has "KNULLI xbox_layout: the screen has A at the bottom" "$OUT" "SCREEN: $lower"
confirm "KNULLI xbox_layout" knulli confirm_button=bottom "$lower"
confirm "KNULLI xbox_layout" knulli confirm_button=right "$printed"
MAPPING=$lower; confirm "Batocera, KNULLI's flag" Batocera.linux confirm_button=auto "$lower"
rm "$W/xbox_layout"
for f in Batocera.linux Batocera REGLinux; do # by position too; the first is PortMaster's name for Batocera
	confirm $f $f confirm_button=auto "$lower"; has "$f: told what automatic is" "$OUT" "SYSTEM: bottom"
	confirm $f $f confirm_button=bottom "$lower"
	confirm $f $f confirm_button=right "$printed"
done
MAPPING="0,Xbox pad,a:b0,b:b1,x:b2,y:b3,"
confirm "KNULLI, Xbox pad" knulli confirm_button=auto "0,Xbox pad,a:b0,b:b1,"
confirm "KNULLI, Xbox pad" knulli confirm_button=right "0,Xbox pad,b:b0,a:b1,"
for f in "xbox $lower" "nintendo $printed"; do
	MAPPING=$'\n'"# ${f% *} layout"$'\n'"${f#* }"; n="ROCKNIX ${f% *}" h=$'\n'"# ${f% *} layout"$'\n'
	confirm "$n" ROCKNIX confirm_button=auto "$h${f#* }"
	confirm "$n" ROCKNIX confirm_button=bottom "$h$lower"
	confirm "$n" ROCKNIX confirm_button=right "$h$printed"
done
h=$'\n'"# custom layout"$'\n'
MAPPING=$h$lower; CUSTOM=$'ABUT="b"\nBBUT="a"' confirm "ROCKNIX custom" ROCKNIX confirm_button=right "$h$printed"
MAPPING=$h$printed; CUSTOM=$'ABUT="a"\nBBUT="b"' confirm "ROCKNIX custom, A on the right" ROCKNIX confirm_button=bottom "$h$lower"
k=060000006d750000020000006f730000,muOS-Keys mlower=x:b7,a:b4,b:b5,y:b6, mprinted=x:b6,a:b5,b:b4,y:b7,
for f in "modern $mlower" "retro $mprinted" "modern x:b4,a:b6,b:b7,y:b5,"; do # the last one: changed by the player
	DB="$W/${f% *}.txt"; : >"$DB"; ln -sf "$DB" "$W/db.txt"; DB="$W/db.txt"; MAPPING="$k,${f#* }start:b13,"
	confirm "muOS ${f% *}" muOS confirm_button=auto "$k,${f#* }start:b13,"
	confirm "muOS $f" muOS confirm_button=bottom "$k,"; for p in a:b4 b:b5 x:b7 y:b6; do has "muOS $f, bottom: $p" "$OUT" ",$p,"; done
	confirm "muOS $f" muOS confirm_button=right "$k,"; for p in a:b5 b:b4 x:b6 y:b7; do has "muOS $f, right: $p" "$OUT" ",$p,"; done
done
DB="$W/modern.txt" MAPPING=$lower confirm "muOS modern, another pad" muOS confirm_button=right "$printed"
DB="$W/retro.txt" MAPPING=$printed confirm "muOS retro, another pad" muOS confirm_button=bottom "$lower"
# The firmware's mapping file: SDL on ROCKNIX prefers it, so the game gets a copy with this pad's line changed and the others kept.
g=0300fd574c050000e60c000011810000 other=030000005e0400008e02000010010000,Pad,a:b0,b:b1,
DB="$W/pads.txt"; printf '%s\n' "$g,DualSense,b:b0,a:b1,y:b2,x:b3," "$other" >"$DB"
MAPPING="$g,DualSense,b:b0,a:b1,y:b2,x:b3," confirm "mapping file" ROCKNIX confirm_button=bottom "$g,DualSense,a:b0,"
f=${OUT#*FILE:}; has "mapping file: this pad" "$f" "$g,DualSense,a:b0,b:b1,"; has "mapping file: other pads" "$f" "$other"
has "mapping file: one line for this pad" "$(grep -c "^$g" <<<"$f")." "1."; has "mapping file: the firmware's stays" "$(cat "$DB")" "$g,DualSense,b:b0,a:b1,"
MAPPING="$g,DualSense,b:b0,a:b1,y:b2,x:b3," confirm "mapping file" ROCKNIX confirm_button=auto "$g,DualSense,b:b0,a:b1,"
has "mapping file, auto: the firmware's own" "${OUT#*FILE:}" "$g,DualSense,b:b0,a:b1,"
DB=
MAPPING=$printed
confirm "another firmware" dArkOS confirm_button=bottom "$lower"; confirm "another firmware" dArkOS confirm_button=right "$printed"
confirm "spelling" dArkOS '#confirm_button=right\r\n Confirm_button=x\n confirm_button = Bottom # mine\r' "$lower"
confirm "unknown value" dArkOS confirm_button=left "$printed"
MAPPING= CONFIRM=
# The settings screen: once, and when R2 is held. The game starts whatever it does.
seen() { [ -e "$W/r/roms/ports/intothebreach/conf/settings_screen_shown" ] && echo yes; }
run knulli 0 untested
has "first start: the screen" "$OUT" "SCREEN: "; has "then the game" "${OUT#*SCREEN: }" "GAME: "; has "the check comes first" "${OUT%%SCREEN*}" "MESSAGE: This is not the tested"; has "remembered" "$(seen)" yes
SEEN=1 run knulli 0 untested; hasnt "later start: no screen" "$OUT" "SCREEN"; has "later start: the game" "$OUT" "GAME: "
SEEN=1 CONFIRM="# mine\nfps=30" run knulli 0 untested; has "the launcher leaves the file alone" "$(cat "$W/r/roms/ports/intothebreach/conf/port_settings.txt")" $'# mine\nfps=30'
for h in early late; do SEEN=1 R2=$h run muOS 2 untested; has "R2 held, $h: the screen" "$OUT" "SCREEN: "; has "R2 held, $h: the game" "$OUT" "GAME: "; hasnt "R2 held, $h: no complaint" "$OUT" "escriptor"; done
SCREEN='kill -SEGV $$' run knulli 0 untested; has "the screen crashes: the game" "$OUT" "GAME: "; has "and only once" "$(seen)" yes
SCREEN='exit 1' run knulli 0 untested; has "the screen fails: the game" "$OUT" "GAME: "
SCREEN=none run knulli 0 untested; has "no such program: the game" "$OUT" "GAME: "
SCREEN='echo "confirm_button=right" >>"$ITB_SETTINGS"' MAPPING=$lower run knulli 0 untested; has "the choice reaches the game" "$OUT" "PAD: $printed"; has "KNULLI: told what automatic is" "$OUT" "SYSTEM: bottom"
MAPPING=$'\n# nintendo layout\n'"$g,DualSense,b:b0,a:b1,y:b2,x:b3," DB="$W/pads.txt" run ROCKNIX 2 untested
has "the screen has A at the bottom" "$OUT" $'SCREEN: \n# nintendo layout\n'"$g,DualSense,a:b0,b:b1,"; has "in the mapping file too" "${OUT#*SCREEN DB: }" "$g,DualSense,a:b0,b:b1,"
has "ROCKNIX nintendo: told what automatic is" "$OUT" "SYSTEM: right"; has "the game still has the firmware's" "$OUT" $'PAD: \n# nintendo layout\n'"$g,DualSense,b:b0,a:b1,"; has "and its file" "${OUT#*FILE:}" "$g,DualSense,b:b0,a:b1,"
DB="$W/modern.txt" MAPPING="$k,x:b6,a:b5,b:b4,y:b7,start:b13," CONFIRM=confirm_button=right run muOS 2 untested; has "muOS, right chosen: A at the bottom in the screen" "${OUT#*SCREEN: }" "$k,x:b7,a:b4,b:b5,y:b6,"; has "and on the right in the game" "${OUT##*GAME: }" ",a:b5,"
# PortMaster until 2025 writes messages only to a console that nobody sees.
hasnt "new PortMaster: its own message" "$OUT" "SHOWN"
OLD_PM=: run knulli 0 none; has "old PortMaster: the port shows the message" "$OUT" "SHOWN 15 s: The game files are missing"; hasnt "and only once" "$OUT" "MESSAGE"
has "and it is in the log" "$(cat "$W/r/roms/ports/intothebreach/log.txt")" "The game files are missing"
OLD_PM=fails=1 run knulli 0 none; has "it cannot be shown: PortMaster's way" "$OUT" "MESSAGE: The game files are missing"
OLD_PM=: run muOS 2 untested 11 "Resource Preload"; has "old PortMaster: start failed in Korean" "$OUT" "SHOWN 10 s: The game closed"; has "and it starts" "$OUT" "GAME: "
# Who moves the pointer? ITB_MODEL: a file with the device's name, as the kernel gives it.
printf 'GameKiddy GKD Pixel2\0' >"$W/pixel2"; printf 'GameKiddy GKD Other\0' >"$W/other"
for n in 0 1 2; do ITB_MODEL="$W/pixel2" run knulli $n untested; has "GKD Pixel 2, $n sticks reported: D-pad pointer" "$OUT" "CURSOR: 1"; has "GKD Pixel 2, $n: one tile per press" "$SETTINGS" '["dpad_select"] = 1'; done
for n in 1 2; do ITB_MODEL="$W/other" run knulli $n untested; hasnt "another device, $n sticks: the stick's pointer" "$OUT" "CURSOR: 1"; done
ITB_MODEL="$W/none" run knulli 0 untested; has "no model name: as reported" "$OUT" "CURSOR: 1"; hasnt "and no complaint" "$OUT" "$W/none"
CONFIRM="dpad_pointer = On # x" ITB_MODEL="$W/other" run ROCKNIX 2 untested; has "dpad_pointer=on" "$OUT" "CURSOR: 1"
CONFIRM="dpad_pointer=off" ITB_MODEL="$W/pixel2" run knulli 0 untested; hasnt "dpad_pointer=off" "$OUT" "CURSOR: 1"
CONFIRM="dpad_pointer=auto" ITB_MODEL="$W/other" run muOS 2 untested; hasnt "dpad_pointer=auto, with sticks" "$OUT" "CURSOR: 1"
# Files named .sh in the port's folder are games of their own on KNULLI.
hasnt "no scripts named .sh in the port's folder" "$(find "$PORT/intothebreach" -name '*.sh')" .sh
[ ! -e "$W/r/roms/ports/intothebreach/check_game.sh" ] && echo "ok: the old one is removed" || { echo "FAILED: the old one is there"; bad=1; }
exit $bad
