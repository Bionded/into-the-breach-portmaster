#!/bin/bash
# Runs the port's launcher against a stand-in PortMaster with made-up game files. usage: launcher_test.sh   (no game files needed)
PORT=$(cd "$(dirname "$0")/../../intothebreach" && pwd); W=$(mktemp -d); trap 'rm -rf "$W"' EXIT; bad=0
sleep() { :; }; export -f sleep # the launcher leaves its messages on the screen for 15 s

PAD=0,pad,a:b0,b:b1,x:b2,y:b3,guide:b8,start:b7,
run() { # <CFW_NAME> <analog sticks> <game: none|untested> [language of the settings] [log of the last start] [what the game does]
	# env: CONFIRM=<lines of port_settings.txt>; sets OUT, RC, SETTINGS, LOG
	# SEEN=1: the settings screen was shown before. R2=<early|late>: held, the watcher ends at once or when asked. SCREEN=<what the screen does>, none: no such program
	rm -rf "$W/r"; mkdir -p "$W/r/xdg/PortMaster" "$W/r/roms/ports"
	cp "$PORT/Into the Breach.sh" "$W/r/roms/ports/"; cp -r "$PORT/intothebreach" "$W/r/roms/ports/"
	local g="$W/r/roms/ports/intothebreach" f
	cp "$(dirname "$PORT")/src/dylib_map.conf" "$g/"
	cat >"$W/r/xdg/PortMaster/control.txt" <<E
directory="${W#/}/r/roms"; CFW_NAME=$1; ESUDO=; GPTOKEYB2=true; ANALOG_STICKS=$2
export SDL_GAMECONTROLLERCONFIG_FILE="$W/pads.txt"
get_controls() { sdl_controllerconfig="$PAD"; }
pm_message() { ${OLD_PM:-: PortMasterDialog}; echo "MESSAGE: \$1"; }
pm_platform_helper() { :; }
pm_finish() { echo FINISHED; }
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
	printf '#!/bin/sh\necho "GAME: $*"; echo "PAD: $SDL_GAMECONTROLLERCONFIG"; echo "STICKS: $ANALOG_STICKS."; echo "FILE: $SDL_GAMECONTROLLERCONFIG_FILE"; echo "SETTINGS: $ITB_SETTINGS"; echo "HOME: $MACHISMO_HOME"\n' >"$g/itb.aarch64"
	echo "$6" >>"$g/itb.aarch64"
	cat >"$g/itb_settings" <<E
#!/bin/bash
if [ "\$1" = r2 ]; then [ "$R2" = early ] && exit 0; read -r; [ "$R2" = late ]; exit; fi
if [ "\$1" = message ]; then echo "SHOWN \$3 s: \$2"; [ "$OLD_PM" != "fails=1" ]; exit; fi
echo "SCREEN: \$SDL_GAMECONTROLLERCONFIG"; echo "SCREEN STICKS: \$ANALOG_STICKS."
$SCREEN
E
	[ "$SCREEN" != none ] || rm "$g/itb_settings"
	[ -z "$SEEN" ] || echo x >"$g/conf/settings_shown"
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
has "no game files: exit 1" "rc=$RC" "rc=1"; has "no game files: PortMaster cleans up" "$OUT" "FINISHED"; has "no game files: message" "$OUT" "MESSAGE: The game files are missing"
run knulli 0 untested
has "untested version: warns" "$OUT" "MESSAGE: This is not the tested version"; has "untested version: starts" "$OUT" "GAME: ./gamedata/a & b/"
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
# The game ends the stand-in itself, as Select + Start would. Without pkill: not every test system has procps.
LEAVE='n=0; while [ $n -lt 50 ]; do for p in /proc/[0-9]*; do case "$(tr "\0" " " <$p/cmdline)" in *"bash ./itb_exit "*) kill ${p#/proc/}; n=99;; esac; done 2>/dev/null; n=$((n+1)); sleep 0.1; done; exec tail -f /dev/null'
run muOS 2 untested 11 "" "$LEAVE"
has "player leaves while loading: not a failed start" "[$LOG]" "[none]"

# Buttons and sticks are the port's own work: the launcher passes on what PortMaster found, on every firmware.
for f in knulli muOS ROCKNIX Batocera.linux dArkOS; do
	for n in 0 2; do
		CONFIRM='confirm_button=right\ndpad_pointer=on' run $f $n untested # a file of 1.2.93
		has "$f, $n sticks: the firmware's mapping" "$OUT" "PAD: $PAD"$'\n'; has "$f, $n: and its file" "$OUT" "FILE: $W/pads.txt"
		has "$f, $n: the screen has the same" "$OUT" "SCREEN: $PAD"$'\n'; has "$f, $n: the screen gets the sticks" "$OUT" "SCREEN STICKS: $n."; has "$f, $n: the game too" "${OUT#*GAME: }" "STICKS: $n."
	done
done
has "the game gets the settings" "$OUT" "SETTINGS: /${W#/}/r/roms/ports/intothebreach/conf/port_settings.txt"; has "and its folder" "$OUT" "HOME: /${W#/}/r/roms/ports/intothebreach/conf"
sed -i 's/ANALOG_STICKS=2//' "$W/r/xdg/PortMaster/control.txt"
OUT=$(XDG_DATA_HOME="$W/r/xdg" timeout 20 bash "$W/r/roms/ports/Into the Breach.sh" 2>&1); has "PortMaster does not know the sticks: the game starts" "$OUT" "STICKS: ."
# The settings screen: once, and when R2 is held. The game starts whatever it does.
seen() { [ -e "$W/r/roms/ports/intothebreach/conf/settings_shown" ] && echo yes; }
run knulli 0 untested
has "first start: the screen" "$OUT" "SCREEN: "; has "then the game" "${OUT#*SCREEN: }" "GAME: "; has "the check comes first" "${OUT%%SCREEN*}" "MESSAGE: This is not the tested"; has "remembered" "$(seen)" yes
SEEN=1 run knulli 0 untested; hasnt "later start: no screen" "$OUT" "SCREEN"; has "later start: the game" "$OUT" "GAME: "
SEEN=1 CONFIRM="# mine\nfps=30" run knulli 0 untested; has "the launcher leaves the file alone" "$(cat "$W/r/roms/ports/intothebreach/conf/port_settings.txt")" $'# mine\nfps=30'
for h in early late; do SEEN=1 R2=$h run muOS 2 untested; has "R2 held, $h: the screen" "$OUT" "SCREEN: "; has "R2 held, $h: the game" "$OUT" "GAME: "; hasnt "R2 held, $h: no complaint" "$OUT" "escriptor"; done
SCREEN='kill -SEGV $$' run knulli 0 untested; has "the screen crashes: the game" "$OUT" "GAME: "; has "and only once" "$(seen)" yes
SCREEN='exit 1' run knulli 0 untested; has "the screen fails: the game" "$OUT" "GAME: "
SCREEN=none run knulli 0 untested; has "no such program: the game" "$OUT" "GAME: "
# PortMaster until 2025 writes messages only to a console that nobody sees.
hasnt "new PortMaster: its own message" "$OUT" "SHOWN"
OLD_PM=: run knulli 0 none; has "old PortMaster: the port shows the message" "$OUT" "SHOWN 15 s: The game files are missing"; hasnt "and only once" "$OUT" "MESSAGE"
has "and it is in the log" "$(cat "$W/r/roms/ports/intothebreach/log.txt")" "The game files are missing"
OLD_PM=fails=1 run knulli 0 none; has "it cannot be shown: PortMaster's way" "$OUT" "MESSAGE: The game files are missing"
OLD_PM=: run muOS 2 untested 11 "Resource Preload"; has "old PortMaster: start failed in Korean" "$OUT" "SHOWN 10 s: The game closed"; has "and it starts" "$OUT" "GAME: "
# Files named .sh in the port's folder are games of their own on KNULLI.
hasnt "no scripts named .sh in the port's folder" "$(find "$PORT/intothebreach" -name '*.sh')" .sh
exit $bad
