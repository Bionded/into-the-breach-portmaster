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
# From PortMaster's script template (licenses/LICENSE.portmaster.txt). This project builds upon the earlier port by 0xAda.3 and Shimon Albo.

GAMEDIR="/$directory/ports/intothebreach"
CONFDIR="$GAMEDIR/conf"
SAVEDIR="$CONFDIR/Library/Application Support/IntoTheBreach"
mkdir -p "$SAVEDIR"
cd "$GAMEDIR"

> "$GAMEDIR/log.txt" && exec > >(tee "$GAMEDIR/log.txt") 2>&1
$ESUDO chmod +x "$GAMEDIR/itb.aarch64" "$GAMEDIR/itb_exit" "$GAMEDIR/itb_settings"

export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
export ANALOG_STICKS
export ITB_SETTINGS="$CONFDIR/port_settings.txt"

# Left over from version 1.2.93 of the port
[ -f README.md ] && rm -f intothebreach.md conf/gamecontrollerdb.txt conf/settings_screen_shown

# PortMaster until 2025 shows messages only on a console nobody sees: there the port shows them itself
say() {
  if [[ "$(declare -f pm_message)" != *PortMasterDialog* ]]; then
    echo "$1"
    ./itb_settings message "$1" "$2" && return
  fi
  pm_message "$1"
  sleep "$2"
}

# Watches for R2, which opens the settings screen, until its input is closed
coproc R2 { exec ./itb_settings r2; }
R2_WATCH=$R2_PID
R2_ASK=${R2[1]}

# Prints the game's folder, or what is wrong. 1: files missing, 2: untested version
FOUND="$(bash ./check_game ./gamedata)"
CHECK=$?
if [ $CHECK -ne 1 ]; then
  APP="${FOUND%%$'\n'*}"
  FOUND="${FOUND#*$'\n'}"
fi
[ $CHECK -ne 0 ] && say "$FOUND" 15
if [ $CHECK -eq 1 ]; then
  pm_finish
  exit 1
fi

# Back to English if the last start did not reach the menu in another language
FALLBACK="$(bash ./language_fallback "$SAVEDIR")"
[ -n "$FALLBACK" ] && say "$FALLBACK" 10

# A crash after "Continue" would lose the run: the port's copy of the save comes back
bash ./restore_save "$SAVEDIR"

if [ -f "${controlfolder}/libgl_${CFW_NAME}.txt" ]; then
  source "${controlfolder}/libgl_${CFW_NAME}.txt"
else
  source "${controlfolder}/libgl_default.txt"
fi
# gl4es needs a GLES context
[ -n "$LIBGL_FB" ] && export ITB_GLES=1

# Settings screen: at the first start, or with R2 held
{ exec {R2_ASK}>&-; } 2>/dev/null
wait $R2_WATCH && HELD=1
if [ -n "$HELD" ] || [ ! -e "$CONFDIR/settings_shown" ]; then
  echo "This file tells the port that its settings screen has been shown. To open it again, hold R2 while the port starts." > "$CONFDIR/settings_shown"
  ./itb_settings
fi

# machismo loads two of the game's own libraries from the player's files
MAP="$(< dylib_map.conf)"
echo "${MAP//"./gamedata/Into the Breach.app/Contents"/"$APP"}" > "$CONFDIR/dylib_map.conf"
export MACHISMO_CONFIG=none MACHISMO_DYLIB_MAP="$CONFDIR/dylib_map.conf" MACHISMO_HOME="$CONFDIR"
export ITB_RESOURCES="$GAMEDIR/$APP/Resources"

pm_platform_helper "$GAMEDIR/itb.aarch64"

# Select + Start ends itb_exit instead of the game, which is then asked to quit and saves
: > "$SAVEDIR/log.txt"
SECONDS=0
./itb.aarch64 "$APP/MacOS/Into the Breach" &
GAME=$!
./itb_exit &
STANDIN=$!
$GPTOKEYB2 "itb_exit" &
wait -n $GAME $STANDIN
# Left within a minute, before the menu: not a failed start for language_fallback
if kill -0 $GAME 2>/dev/null && [ $SECONDS -lt 60 ] && ! grep -q "Running Game" "$SAVEDIR/log.txt"; then LEFT=1; fi
kill -TERM $GAME 2>/dev/null
for i in {1..50}; do kill -0 $GAME 2>/dev/null || break; sleep 0.1; done
kill -9 $GAME $STANDIN 2>/dev/null
[ -n "$LEFT" ] && rm -f "$SAVEDIR/log.txt"

pm_finish
