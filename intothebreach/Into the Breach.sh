#!/bin/bash

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"

get_controls
# Up to here, the log file, libgl_*.txt and pm_finish: PortMaster's script template, https://portmaster.games/contribute/porting/script-templates/
# (MIT, licenses/LICENSE.portmaster.txt). The rest is this port's own. This project builds upon the earlier port by 0xAda.3 and Shimon Albo.

GAMEDIR="/$directory/ports/intothebreach"
CONFDIR="$GAMEDIR/conf"
mkdir -p "$CONFDIR"

cd "$GAMEDIR" || exit 1
> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
$ESUDO chmod +x "$GAMEDIR/itb.aarch64" "$GAMEDIR/itb_exit" "$GAMEDIR/itb_settings"

# Left over from packages that named them .sh: EmulationStation lists such files as games of their own.
rm -f "$GAMEDIR"/{check_game,restore_save,language_fallback}.sh

# <message> <seconds>: tells the player something. In PortMaster until 2025, which KNULLI still installs without a network, pm_message
# writes only to a console that nobody sees. There the port's own program shows the message, until a button is pressed.
say() {
  case "$(declare -f pm_message)" in
  *PortMasterDialog*) pm_message "$1"; sleep "$2" ;;
  *)
    echo "$1"
    SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig" "$GAMEDIR/itb_settings" message "$1" "$2" || { pm_message "$1"; sleep "$2"; }
    ;;
  esac
}

# Is R2 held? Then the settings screen opens again. Watched from here until the answer is needed, so that no start waits for it.
# The two variables must be copied: bash forgets them when the process ends.
coproc R2 { SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig" exec "$GAMEDIR/itb_settings" r2; }
R2_WATCH=$R2_PID R2_ASK=${R2[1]}

# Where are the game files, and are they the right ones? 1: no, 2: a version that was not tested.
# They are used where they are: no copy, nothing to unpack, so there is no setup that could be interrupted.
FOUND="$(bash "$GAMEDIR/check_game" ./gamedata)"
CHECK=$?
if [ $CHECK -ne 1 ]; then
  APP="${FOUND%%$'\n'*}"
  FOUND="${FOUND#*$'\n'}"
fi
if [ $CHECK -ne 0 ]; then
  say "$FOUND" 15
  [ $CHECK -eq 2 ] || exit 1
fi

if [ -f "${controlfolder}/libgl_${CFW_NAME}.txt" ]; then
  source "${controlfolder}/libgl_${CFW_NAME}.txt"
else
  source "${controlfolder}/libgl_default.txt"
fi
# Set where the firmware has only OpenGL ES: gl4es then needs a GLES 2 context.
[ -n "$LIBGL_FB" ] && export ITB_GLES=1

# The port's own settings. The file is made at the first start, see src/settings.c.
export ITB_SETTINGS="$CONFDIR/port_settings.txt"

# <name>: its value in the player's settings, in small letters
setting() {
  sed -nE 's/^[[:space:]]*'"$1"'[[:space:]]*=[[:space:]]*([^#[:space:]]*).*/\1/p' "$ITB_SETTINGS" 2>/dev/null | tail -n 1 | tr 'A-Z' 'a-z'
}

# Without sticks the D-pad moves the pointer. PortMaster counts the axes that the pad declares, and the GKD Pixel 2's pad declares
# four although it has no sticks.
case "$({ tr -d '\0' < "${ITB_MODEL:-/proc/device-tree/model}"; } 2>/dev/null)" in
*"GKD Pixel2"*) ANALOG_STICKS=0 ;;
esac
case "$(setting dpad_pointer)" in
on) ANALOG_STICKS=0 ;;
off) ANALOG_STICKS=2 ;;
esac
if [ "${ANALOG_STICKS:-2}" -lt 1 ]; then
  export ITB_DPAD_CURSOR=1
  DPAD_SELECT='["dpad_select"] = 1, '
fi

# No way to the menu in the chosen language? Then in English.
SAVEDIR="$CONFDIR/Library/Application Support/IntoTheBreach"
mkdir -p "$SAVEDIR"
FALLBACK="$(bash "$GAMEDIR/language_fallback" "$SAVEDIR")"
if [ -n "$FALLBACK" ]; then
  say "$FALLBACK" 10
fi

# Only now: the messages above need PortMaster's own folders.
export MACHISMO_HOME="$CONFDIR"
export ITB_RESOURCES="$GAMEDIR/$APP/Resources"
# Two of the game's own libraries are loaded from the player's files.
MAP="$(< dylib_map.conf)"
FIXED="./gamedata/Into the Breach.app/Contents"
echo "${MAP//"$FIXED"/"$APP"}" > "$CONFDIR/dylib_map.conf"
export MACHISMO_CONFIG=none MACHISMO_DYLIB_MAP="$CONFDIR/dylib_map.conf"

# First start: full screen, large font and, without sticks, one tile per press. Later the player's choice counts.
[ -f "$SAVEDIR/settings.lua" ] || echo "Settings = { [\"fullscreen\"] = 1, [\"large_font\"] = 1, $DPAD_SELECT}" > "$SAVEDIR/settings.lua"
bash "$GAMEDIR/restore_save" "$SAVEDIR"

# Where is the firmware's "A", which confirms in the game? KNULLI and its relatives map by position: at the bottom. The others go by the
# letters of handhelds, A on the right, unless the player has set the firmware to an Xbox layout.
NOW=right
case "$CFW_NAME" in
knulli|Batocera*|REGLinux) # PortMaster says Batocera.linux
  NOW=bottom
  # KNULLI's setting xbox_layout, for all ports or one of them, puts it on the right
  [ "$CFW_NAME" = knulli ] && [ -e /var/run/ports_xbox_layout.flag ] && NOW=right
  ;;
muOS) case "$(readlink -f "$SDL_GAMECONTROLLERCONFIG_FILE")" in *modern*) NOW=bottom ;; esac ;;
esac
case "$sdl_controllerconfig" in
*"# xbox"*) NOW=bottom ;; # ROCKNIX writes its layout into the mapping
*"# custom"*) grep -q '^ABUT="b"' "$controlfolder/controller_layout/custom_layout.txt" 2>/dev/null && NOW=bottom ;;
esac

# <bottom|right>: gives SDL a mapping with "A" there. PAD is the firmware's, PAD_FILE its mapping file.
PAD="$sdl_controllerconfig" PAD_FILE="$SDL_GAMECONTROLLERCONFIG_FILE"
layout() {
  local keys
  sdl_controllerconfig="$PAD"
  [ $NOW = "$1" ] || sdl_controllerconfig="$(echo "$PAD" | sed -E 's/,a:/,A:/;s/,b:/,a:/;s/,A:/,b:/;s/,x:/,X:/;s/,y:/,x:/;s/,X:/,y:/')"
  # muOS has one pad of its own with fixed numbers, but the player can change the mapping of both layouts: set it outright.
  [ "$1" = bottom ] && keys=(4 5 7 6) || keys=(5 4 6 7)
  sdl_controllerconfig="$(echo "$sdl_controllerconfig" | sed -E "/^060000006d750000020000006f730000,/{s/,a:b[0-9]+/,a:b${keys[0]}/;s/,b:b[0-9]+/,b:b${keys[1]}/;s/,x:b[0-9]+/,x:b${keys[2]}/;s/,y:b[0-9]+/,y:b${keys[3]}/}")"
}
# Passes the mapping on. On ROCKNIX SDL prefers the firmware's mapping file to the variable, so SDL also gets a copy of that file with
# our lines.
use_layout() {
  export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
  if [ -f "$PAD_FILE" ]; then
    { grep -vFf <(grep -oE '^[0-9a-f]{32},' <<< "$sdl_controllerconfig") "$PAD_FILE"; echo "$sdl_controllerconfig"; } > "$CONFDIR/gamecontrollerdb.txt"
    export SDL_GAMECONTROLLERCONFIG_FILE="$CONFDIR/gamecontrollerdb.txt"
  fi
}

# The settings screen: once, and when R2 is held. R2 is asked for as late as possible, so that there is time to press it. The mark is
# written before the screen opens, so that a screen that fails does so only once. The game starts however it ends. On this screen "A"
# is always the lower button and "B" the right one.
{ exec {R2_ASK}>&-; } 2>/dev/null # bash may have closed it already
wait $R2_WATCH && HELD=1
SHOWN="$CONFDIR/settings_screen_shown"
if [ -n "$HELD" ] || [ ! -e "$SHOWN" ]; then
  echo "This file tells the port that its settings screen has been shown. To open it again, hold R2 while the port starts." > "$SHOWN"
  (layout bottom; use_layout; ITB_SYSTEM_CONFIRM=$NOW ./itb_settings)
fi

# Which face button confirms? Without a choice of the player the mapping stays as the firmware has it.
# The game's pictures never change: the button that confirms is always its Xbox "A".
CONFIRM="$(setting confirm_button)"
case "$CONFIRM" in
bottom|right)
  layout "$CONFIRM"
  echo "confirm_button=$CONFIRM"
  ;;
*) CONFIRM= ;;
esac
# The game also needs a right stick click; without sticks the menu button does it.
[ -n "$ITB_DPAD_CURSOR" ] && sdl_controllerconfig="$(echo "$sdl_controllerconfig" | sed -E '/rightstick:/!s/,guide:/,rightstick:/')"
[ -n "$CONFIRM" ] && use_layout || export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"

pm_platform_helper "$GAMEDIR/itb.aarch64"

# "Continue" deletes the save until the game writes the next one. The exit shortcut (Select + Start) kills at once and
# would lose the run. So it gets a stand-in to kill, and the game is asked to quit: it saves then.
: > "$SAVEDIR/log.txt" # see language_fallback
SECONDS=0
./itb.aarch64 "$APP/MacOS/Into the Breach" &
GAME=$!
./itb_exit &
STANDIN=$!
$GPTOKEYB2 "itb_exit" &
wait -n $GAME $STANDIN
# The player left while the game was loading: no failed start. After a minute it is one, the game hangs.
if kill -0 $GAME 2>/dev/null && [ $SECONDS -lt 60 ] && ! grep -q "Running Game" "$SAVEDIR/log.txt"; then LEFT=1; fi
kill -TERM $GAME 2>/dev/null
for i in {1..50}; do kill -0 $GAME 2>/dev/null || break; sleep 0.1; done
kill -9 $GAME $STANDIN 2>/dev/null
[ -n "$LEFT" ] && rm -f "$SAVEDIR/log.txt"

pm_finish
