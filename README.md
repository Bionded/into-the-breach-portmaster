# Into the Breach for Linux handhelds

An unofficial port of [Into the Breach](https://subsetgames.com), the turn-based strategy game by Subset Games, for 64-bit ARM handhelds with
[PortMaster](https://portmaster.games). It runs the game's own macOS build on Linux, with no CPU emulation.

<p align="center"><img src="intothebreach/screenshot.png" alt="Into the Breach on a handheld: a mission" width="480"></p>

**No game files are included.** You need your own copy from [Steam](https://store.steampowered.com/app/590380/Into_the_Breach/). [GOG's version does not work](#why-gogs-version-does-not-work).
You do not need a Mac. This project is not affiliated with Subset Games, Valve or Apple.

## Install

Download `intothebreach.zip` from the [releases page](../../releases), then:

1. Put `intothebreach.zip` into PortMaster's `autoinstall` folder without unpacking it, then start PortMaster.
2. On any computer with Steam, open the Steam console: enter `steam://open/console` in the Windows Run dialog (Windows key + R) or in a browser.
3. In the console, enter `download_depot 590380 590382 2336337887533649473` and wait until Steam shows the folder it downloaded to. It shows no progress.
4. Copy the whole `Into the Breach.app` folder from there to `ports/intothebreach/gamedata` on your SD card.
5. Start "Into the Breach" from Ports. Loading takes up to half a minute.

[INSTALL.md](INSTALL.md) lists the folders for each firmware and helps if something goes wrong or your handheld has no Wi-Fi.

Controls and settings are in the [player's README](intothebreach/README.md).

## Tested handhelds

| Handheld | Firmware | FPS |
|--|--|--|
| Anbernic RG35XX SP | KNULLI Scarab | 57-60, 47-54 in rain |
| TrimUI Brick | muOS 2612 | 51-60 |
| Mangmi Air X | ROCKNIX 20261201 | 96-103 without a frame limit |
| GKD Pixel 2 (set "Analog sticks" to No) | KNULLI Scarab | 20-32, 18-22 in rain |

These are frames per second in the missions I tried; others may differ.

## Known limitations

- Made for version 1.2.93 of the game. Other versions start after a warning, but may not work properly.
- The screen must be at least 640x480, and the handheld needs 1 GB of memory.
- No Steam achievements or cloud saves.

## Report a bug

Open an issue with your handheld, your firmware, what happened and the [log files](INSTALL.md#logs-to-send). Copy the logs before you start the game again, and never attach game files.

## Build and test

    ./package.sh              # builds everything in Docker and creates dist/intothebreach.zip
    bash src/tests/run.sh     # runs the tests that need neither a handheld nor the game

Building needs an x86_64 computer with Docker, zip, python3 and an internet connection. The tests need gcc, stb_truetype and the DejaVu fonts (`libstb-dev` and `fonts-dejavu-extra` on Debian and Ubuntu).
`src/tests/build.sh` builds one more test, which only runs on arm64.

The debug log is on for now: what the game requests, sound and video drivers, C++ exceptions and Lua errors go to the game's `error.txt`. `ITB_SHIM_LOG=0` in the launcher turns it off, and
`LOG_BY_DEFAULT` in [`log.h`](src/log.h) sets the default. For more, set these in the launcher: `ITB_FRAMES=60` logs frame times, `ITB_FONT_LOG=1` logs font memory, `ITB_DRAW=<w>x<h>` sets the rendering
resolution, and `ITB_NO_FBO=1` turns off the framebuffer object.

## How it works

- [`Into the Breach.sh`](intothebreach/Into%20the%20Breach.sh) checks the game files with [`check_game`](intothebreach/intothebreach/check_game), shows the settings screen and starts the game.
- [machismo](https://github.com/bmdhacks/machismo) loads the macOS program into a Linux process. [`dylib_map.conf`](src/dylib_map.conf) maps Apple's libraries to Linux ones.
- [`itb_macos_shim.c`](src/itb_macos_shim.c) fills the gaps: threads, character tables, sound through SDL2, and a [stand-in for Steam's library](#what-the-steam-stand-in-does).
- [`init.c`](src/init.c) starts SDL without the parts a firmware lacks.
- [`sound.c`](src/sound.c) opens the sound device with the buffer from the settings, and logs what the firmware gives and whether sound came too late.
- [`scale.c`](src/scale.c) scales the image to the screen, [`pace.c`](src/pace.c) limits the frame rate, and [`fonts.c`](src/fonts.c) loads fonts on demand to save memory.
- [`input.c`](src/input.c) swaps the face buttons if the player wants that, and makes the menu button the stick click on handhelds without sticks.
- [`itb_settings.c`](src/itb_settings.c) is the settings screen, and [`settings.c`](src/settings.c) reads and writes the settings file.
- [gl4es](https://github.com/ptitSeb/gl4es) translates OpenGL to OpenGL ES where the firmware only has the latter.
- [`patches`](src/patches) contains the changes to machismo, gl4es and libc++. [`build.sh`](src/build.sh) pins the exact versions.

A few calls inside the game are redirected in memory, in version 1.2.93 only. The game's files are never modified.

## Why GOG's version does not work

The reason is the processor, not the store. This port runs the game's own arm64 build, and only Steam's macOS version includes one. GOG's macOS version is x86_64 only, and so are the Linux
versions from both stores. They would need a CPU emulator such as box64, which this port does not use.

## What the Steam stand-in does

The game is linked to Steam's library, whose only job is to talk to a running Steam client. Handhelds have none, so [`itb_macos_shim.c`](src/itb_macos_shim.c) provides the eight functions the game
imports. `SteamAPI_Init` returns false, meaning that Steam cannot be reached; the others do nothing or return nothing. The game logs "SteamAPI_Init() failed." and carries on by itself.

This is not a Steam emulator. It does not fake a login or ownership, and none of the port's in-memory changes touch calls to Steam or ownership checks.

## Credits

This port is by **Bionded**. This project builds upon the earlier port by **0xAda.3** and **Shimon Albo**, and the idea for the controls without sticks is theirs. No code or text from that port is included.
The settings screen is modelled on the option list in the PortMaster port of The Binding of Isaac: Rebirth.

Thanks to Subset Games for the game, to bmdhacks for machismo, to the [Darling project](https://www.darlinghq.org) it is based on, to ptitSeb for gl4es, and to Knifethrower, whose PM-Porting-Tools
provided one of the patches.

Large parts of this port's own code and texts were written with an AI assistant (Claude).

## Licence

This port's own code and texts are Copyright (C) 2026 Bionded, under the [GPL-3.0](LICENSE), without any warranty. Third-party parts keep their own licences, see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

Into the Breach is the work of Subset Games. The game art in the screenshot and the cover, including the logo, belongs to them.
