# Third-party notices

This port's own code and texts are licensed under the [GPL-3.0](LICENSE), Copyright (C) 2026 Bionded. Third-party parts keep their own licences. The licence texts are in
[`licenses`](intothebreach/intothebreach/licenses), except the font licence, which is added when the package is built. [`build.sh`](src/build.sh) pins the exact versions.

| Part | Where it is used | Licence |
|--|--|--|
| [machismo](https://github.com/bmdhacks/machismo), based on [Darling](https://www.darlinghq.org) | the package, and the `machismo-*` patches | GPL-3.0 |
| [gl4es](https://github.com/ptitSeb/gl4es) | the package, and the `gl4es-*` patch | MIT |
| [libc++ and libc++abi](https://libcxx.llvm.org) | the package, and the `libcxx-*` patch | Apache-2.0 with LLVM exception |
| [stb_truetype](https://github.com/nothings/stb) | built into the settings screen | MIT or public domain |
| [DejaVu fonts](https://dejavu-fonts.github.io) | the package | Bitstream Vera and Arev licence |
| [PortMaster](https://portmaster.games)'s [script template](https://portmaster.games/contribute/porting/script-templates/) | the basic structure of `Into the Breach.sh`: finding PortMaster, `control.txt`, the log file, `libgl_*.txt`, `pm_finish` | MIT |
| `itb_patches` by 0xAda.3 | ideas only, no code: using the D-pad as a pointer on the island map, and loading some languages' large fonts only when needed | MIT |

## The port by 0xAda.3 and Shimon Albo

This project builds upon their earlier port, so I credit them both. The idea for the controls without sticks is theirs. I made the code, descriptions and images here from scratch: a line-by-line
comparison found nothing from that port except PortMaster's script template, which both ports use.

## The game

Into the Breach is the work of [Subset Games](https://subsetgames.com). Neither this repository nor the package contains any game files.

`intothebreach/screenshot.png` is a screenshot of the running game. `intothebreach/cover.png` combines that screenshot with the game's logo from its
[Steam](https://store.steampowered.com/app/590380/Into_the_Breach/) page. The art and the logo in both belong to Subset Games and are not covered by the licences above.
