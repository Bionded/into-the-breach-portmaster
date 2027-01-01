# Changelog

## 1.2.93-4

- Fixed: gaps in the sound when a firmware fetches much sound at once. The port now takes it from the game in small pieces. On the TrimUI Brick with NXRedux, where the sound stuttered, I measured no more gaps
- New setting `audio_buffer` in `port_settings.txt`, for sound that stutters: 1024, 2048 or 4096 samples. The default is now 2048, it was 1024 before; on some handhelds sounds come about 0.05 seconds later with it. If the sound still stutters, try 4096. Some firmwares, such as NXRedux, always use their own size; the line `sound received` in `error.txt` shows it. Your other settings are kept
- The port now writes a debug log to `error.txt` without any change to the launcher, so that the logs you send help at once. It also shows which sound format the firmware uses and whether sound came too late. To turn it off, add `export ITB_SHIM_LOG=0` to the launcher

## 1.2.93-3

- Fixed: on firmwares whose SDL2 has no sensor support, such as NXRedux on the TrimUI Brick Pro, the game closed right after the settings screen
- Fixed: after an update from 1.2.93 on a handheld without sticks, the D-pad now jumps between units in missions if "Analog sticks" is set to Yes
- If SDL cannot start, the reason is now always in `error.txt`

## 1.2.93-2

**If you update from 1.2.93:** the settings screen opens once more, because two settings have changed. Your saves, game files and other settings are kept.

- **Confirm button** is now Standard (your system's layout) or Swapped, and starts as Standard again. If the wrong button confirms, press the one you want on that line.
- **GKD Pixel 2:** set "Analog sticks" to No, or the D-pad will not move the pointer. If you have already closed the screen, hold R2 while the port starts to open it again.

**Changes**

- New setting "Analog sticks": choose No to move the pointer with the D-pad. It replaces `dpad_pointer` in the settings file, and your choice there is carried over
- A shorter launcher, closer to PortMaster's template

## 1.2.93

The first release, for version 1.2.93 of the game.

**You need your own copy of the game from Steam.** GOG's version does not work. You do not need a Mac.

**Features**

- Runs the game's own macOS build without modifying its files
- Playable with sticks or with the D-pad alone
- Automatic resolution scaling for screens of 640x480 and up, with larger text on large screens
- A settings screen for the confirm button, frame limit, FPS counter, pointer speed and text size
- All 17 languages, even with 1 GB of memory
- Keeps your run if the game stops after "Continue"

**Tested handhelds**

- Anbernic RG35XX SP with KNULLI Scarab: 57-60 FPS, 47-54 in rain
- TrimUI Brick with muOS 2612: 51-60 FPS
- Mangmi Air X with ROCKNIX 20261201: 60 FPS
- GKD Pixel 2 with KNULLI Scarab: 20-32 FPS

The README explains how to install the port.
