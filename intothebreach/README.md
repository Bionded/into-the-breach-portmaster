## Notes

This is an unofficial fan port of Into the Breach, the turn-based strategy game by [Subset Games](https://subsetgames.com), for Linux handhelds with a
64-bit ARM processor. It runs the game's own macOS build and is not affiliated with Subset Games, Valve or Apple.

**No game files are included.** You need your own copy from [Steam](https://store.steampowered.com/app/590380/Into_the_Breach/). [GOG's version does not work](#why-gogs-version-does-not-work).

You also need a handheld with 1 GB of memory, a screen of at least 640x480 and about 1 GB of free space on the SD card. You do not need a Mac.

## Install

1. Put `intothebreach.zip` into PortMaster's `autoinstall` folder without unpacking it, then start PortMaster.
2. On any computer with Steam, open the Steam console: enter `steam://open/console` in the Windows Run dialog (Windows key + R) or in a browser.
3. In the console, enter `download_depot 590380 590382 2336337887533649473` and wait until Steam shows the folder it downloaded to. It shows no progress.
4. Copy the whole `Into the Breach.app` folder from there to `ports/intothebreach/gamedata` on your SD card.
5. Start "Into the Breach" from Ports. Loading takes up to half a minute.

[INSTALL.md](../INSTALL.md) lists the folders for each firmware and helps if something goes wrong or your handheld has no Wi-Fi.

The first time, a settings screen appears. Press the bottom or right face button to play right away. **On the GKD Pixel 2**, set "Analog sticks" to No first.

## Controls

| Button | Menus | Map | Mission |
|--|--|--|--|
| D-pad, "Analog sticks" set to No | Navigate | Move the pointer | Move one tile per press |
| D-pad, "Analog sticks" set to Yes | Navigate | Show tooltips for the top bar | Jump from unit to unit |
| Left stick | Navigate | Move the pointer | Move the cursor to any tile |
| A | Confirm | Open a region, start a mission | Select, move, fire |
| B | Back | Back | Cancel |
| X | | Mech upgrades | Repair |
| Y | | | End turn |
| L1 | | Previous top bar tooltip | **Hold: show unit info** |
| R1 | | Next top bar tooltip | |
| L2 / R2 | Change a value | Previous / next mech in the upgrades | Undo move / aim the weapon |
| Start | | Menu | Menu |
| Select | | | Reset turn |
| Menu, or right stick click (TrimUI Brick with muOS: F2) | | | Hold: show turn order |
| L1 + R1 + Select | Next frame limit | Next frame limit | Next frame limit |
| Select + Start (on ROCKNIX also L1 + Start + Select) | Save and quit | Save and quit | Save and quit |

- **Holding L1 always shows unit info**, even when the game does not display the hint. In missions it is labelled "Info" at the top of the screen, but in French, German,
  Russian, Portuguese, Spanish and Swedish the game hides that hint at 1024x768 because there is no room. This also applies to 640x480 screens, where the game renders at 1024x768.
- On the map, L1 and R1 only show tooltips if "Analog sticks" is set to No, although the screen shows a D-pad there.

### Which button is A?

**The game always shows Xbox button names.** A is the button that confirms and B is the one that cancels, whatever is printed on them. The table above uses the
same names. Which physical button is A depends on your system:

| System, with "Confirm button" set to Standard | Button that confirms |
|--|--|
| KNULLI | bottom button, labelled B |
| KNULLI with "SWITCH A/B and X/Y" on for ports | right button, labelled A |
| Batocera, REG-Linux (not tested) | bottom button, labelled B |
| muOS, `retro` layout | right button, labelled A |
| muOS, `modern` layout | bottom button, labelled B |
| ROCKNIX, `nintendo` controller layout (its default) | right button, labelled A |
| ROCKNIX, `xbox` controller layout | bottom button, labelled B |

The labels above are for handhelds with A on the right. On those, if the bottom button confirms, the game's A means the button labelled B, B means A, X means Y and Y means X.
If the right button confirms, the game's button names match the labels.

If you prefer it the other way round, set "Confirm button" to Swapped: A and B change places, and so do X and Y.

## Settings

Most settings are in the game's own Options menu. The port adds its own settings screen, which appears before the game the first time you start it.

- **To open it again, hold R2 while the port starts**, and let go when the screen appears.
- Use up and down to select a setting, and left and right to change it. Press Start at any time to start the game.
- "Confirm button": press the button you want to use to confirm. On this screen, both the bottom and the right button always work.
- "Analog sticks" shows what your system reports. Choose No if the D-pad should move the pointer. The GKD Pixel 2 has no sticks but reports some, so set it to No there.

The same settings, and `audio_buffer`, are in the text file `ports/intothebreach/conf/port_settings.txt`. Changes to the file take effect the next time you start the game, and any comments you add are kept.
The first column shows the defaults, which are also used if a value is not valid.

| Line | Values | What it does |
|--|--|--|
| `confirm_button=standard` | `standard`, `swapped` | `standard` keeps the system's button layout. `swapped` makes A and B change places, and X and Y too |
| `sticks=auto` | `auto`, `on`, `off` | Whether the handheld has analog sticks. `auto` uses what the system reports. With `off`, the D-pad moves the pointer on the maps and one tile per press in missions, and the menu button shows the turn order |
| `fps=60` | `60`, `30`, `off` | Limits the frames per second. `30` saves battery and looks steadier on handhelds that can hold 30 but not 60. The game runs at the same speed; only the enemy's turn takes slightly longer |
| `show_fps=off` | `off`, `on` | Shows the frames per second as a small number at the edge of the screen |
| `fps_position=7` | `1` to `9` except `5` | Where that number appears, laid out like a number pad: `7` is the top left, `3` the bottom right. In the corners it can cover buttons or text; `6` covers the least |
| `pointer_speed=auto` | `auto`, or `0.5` to `3` | Pointer speed on the maps. `1` is the game's own speed. `auto` is 1.25 on large screens where the image is enlarged, and 1 on all others |
| `text=auto` | `auto`, `large`, `normal` | Size of text and panels, see below. The settings screen only shows this if it makes a difference on your screen |
| `audio_buffer=2048` | `1024`, `2048`, `4096` | Sound buffer in samples. Larger helps if the sound stutters, but sounds come a little later. Only in this file, not on the settings screen |

**Text size:** the game does not enlarge its text on large screens, so the port can render at a lower resolution and enlarge the image. `auto` does this if text becomes at
least a quarter larger: at 1920x1080, text is 1.5 times as large. `large` does it on every screen larger than the game needs, and `normal` never does. On small screens, such as
640x480, the image is already scaled down to fit, so text cannot be made larger this way. The game's own "Larger Fonts" option works with all three.

**If the sound stutters,** set `audio_buffer=4096` in that file and start the game again. Some firmwares, such as NXRedux on the TrimUI Brick, always use their own buffer size, and the setting changes nothing there.
The line `sound received` in `error.txt` shows the size in use. If the sound still stutters, please [send the logs](../INSTALL.md#logs-to-send).

## Known limitations

- **Tested** on the Anbernic RG35XX SP and the GKD Pixel 2 with KNULLI, the TrimUI Brick with muOS and NXRedux 2.5.1, and the Mangmi Air X with ROCKNIX.
  A player tested the TrimUI Brick Pro with NXRedux 2.5.1. Other handhelds may work.
- **Speed:** in the missions I tried, the Mangmi Air X held 60 frames per second, the TrimUI Brick ran at 51-60 (47-55 with NXRedux), the RG35XX SP at 57-60 (47-54 in rain) and the GKD Pixel 2
  at 20-32 (18-22 in rain). `fps=30` was steady on the TrimUI Brick and the RG35XX SP, but the GKD Pixel 2 does not always reach 30.
- **Game version:** made for 1.2.93. Other versions start after a warning, but without the port's in-game changes. For example, the D-pad may not move the pointer.
- **Saves:** "Continue" removes the saved run until the game saves again. The port keeps a copy and restores it at the next start if the game crashed or the battery ran out.
  A run you lost or abandoned stays lost.
- **Languages:** all 17 work. If the game closes before reaching the menu in a language other than English, the next start is in English.
- **No Steam achievements or cloud saves.** The game cannot reach Steam on the handheld and carries on without it. The port does not fake a login or ownership, and it removes
  no Steam or ownership checks from the game.

## Why GOG's version does not work

The reason is the processor, not the store. This port runs the game's own build for ARM processors, and only Steam's macOS version includes one. GOG's macOS version is for Intel
processors only, and the Linux versions from both stores are for Intel and AMD processors.

## Compile

The source code of my own parts, all patches and the build script are in `intothebreach/src`. To build the package, clone [the repository](https://github.com/Bionded/into-the-breach-portmaster) and
run `./package.sh` on an x86_64 computer with Docker, zip, python3 and an internet connection. `src/build.sh` names the exact versions of machismo, gl4es and libc++.

## Credits and licences

This port is by **Bionded**. This project builds upon the earlier port by **0xAda.3** and **Shimon Albo**, and the idea for the controls without sticks is theirs. No code or text from that port is included.
The settings screen is modelled on the option list in the PortMaster port of The Binding of Isaac: Rebirth.

The game is the work of Subset Games, and so is the art in `screenshot.png` and `cover.png`, including the logo. Thanks to them, to bmdhacks for [machismo](https://github.com/bmdhacks/machismo), to the
[Darling project](https://www.darlinghq.org) it is based on, and to ptitSeb for [gl4es](https://github.com/ptitSeb/gl4es).

Large parts of this port's own code and texts were written with an AI assistant (Claude).

| Part | Licence, in `intothebreach/licenses` |
|--|--|
| This port's own code and texts, Copyright (C) 2026 Bionded, including `libitb_macos_shim.so` and `itb_settings` | GPL-3.0 |
| machismo (`itb.aarch64`, `libsystem_shim.so`) | GPL-3.0 |
| libc++ | Apache-2.0 with LLVM exception |
| libc++abi | Apache-2.0 with LLVM exception |
| gl4es | MIT |
| stb_truetype (in `itb_settings`) | MIT or public domain |
| DejaVu fonts (settings screen) | Bitstream Vera and Arev licence |
| The launcher's basic structure, from PortMaster's script template | MIT |
| Ideas from 0xAda.3's `itb_patches` (none of its code is included) | MIT |
| The game art in `screenshot.png` and `cover.png` | Subset Games, all rights reserved. Not covered by the licences above |
