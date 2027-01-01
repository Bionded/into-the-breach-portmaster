# Installation help

The normal installation is in the [README](intothebreach/README.md#install). This page is for when you need more.

## Folders for each firmware

| Firmware | `autoinstall` folder | Folder for `Into the Breach.app` |
|--|--|--|
| KNULLI | `/userdata/roms/ports/autoinstall` | `/userdata/roms/ports/intothebreach/gamedata` |
| muOS | `/mnt/mmc/ports/autoinstall` | `/mnt/mmc/ports/intothebreach/gamedata` |
| ROCKNIX, AmberELEC, ArkOS, dArkOS | `/roms/ports/autoinstall` | `/roms/ports/intothebreach/gamedata` |
| spruceOS | `/mnt/SDCARD/Roms/ports/autoinstall` | `/mnt/SDCARD/Roms/ports/intothebreach/gamedata` |
| TrimUI stock | `/mnt/SDCARD/Apps/PortMaster/PortMaster/autoinstall` | `/mnt/SDCARD/Data/ports/intothebreach/gamedata` |

- If there is no `autoinstall` folder, create it.
- In a card reader, KNULLI's `/userdata` is the drive `SHARE`.
- On muOS, use `ports` at the top level of the card, not `ROMS/Ports`.
- With a second SD card, muOS uses `/mnt/sdcard` and ArkOS uses `/roms2`.
- I have tested KNULLI, muOS, ROCKNIX and, on the TrimUI Brick, NXRedux 2.5.1. A player tested NXRedux on the TrimUI Brick Pro. For NXRedux, see [Manual installation](#manual-installation).

## Manual installation

Use this for **KNULLI without Wi-Fi**, or if PortMaster does not install the zip. It does not work on spruceOS or TrimUI stock.

1. PortMaster must be installed. On KNULLI, press Start and choose Device Settings, Install PortMaster. This works without Wi-Fi.
2. Turn the handheld off and put its SD card into your computer. **If Windows offers to format the card, choose Cancel.**
3. Unpack `intothebreach.zip`. Copy `Into the Breach.sh` and the `intothebreach` folder to your `ports` folder (KNULLI: `roms/ports` on `SHARE`).
   On muOS, `Into the Breach.sh` goes into `ROMS/Ports` and the `intothebreach` folder into `ports`.
   On NXRedux, which has no `autoinstall`, `Into the Breach.sh` goes into `Roms/Ports (PORTS)` and the `intothebreach` folder into `Roms/Ports (PORTS)/.ports`.
   The folder for `Into the Breach.app` is then `Roms/Ports (PORTS)/.ports/intothebreach/gamedata`.
4. Copy `Into the Breach.app` to `intothebreach/gamedata`, eject the card and start the handheld.

If Windows cannot open `SHARE`, assign it a drive letter in Disk Management. If it is formatted as ext4, you need a Linux computer.

## Where Steam puts the files

Steam shows the folder when the download is complete. It is usually:

- **Windows:** `C:\Program Files (x86)\Steam\steamapps\content\app_590380\depot_590382`
- **Linux:** `steamapps/content/app_590380/depot_590382` in `~/.steam/steam` or `~/.steam/steam/ubuntu12_32`
- **Mac:** in `~/Library/Application Support/Steam`

If the console does not open, try `steam://nav/console`. If Steam refuses the download, leave out the last number to get the current version.

## Troubleshooting

| Problem | Solution |
|--|--|
| The game is not in Ports | Restart the handheld. On KNULLI, you can also use Game Settings, Update Gamelists |
| Black screen for more than two minutes | Press Select + Start, or hold the power button. Then report a bug |
| Back in the menu without a message | Read `log.txt`. If there is none, PortMaster is missing or the `intothebreach` folder is in the wrong place |
| The wrong button confirms | Hold R2 while the port starts and press the button you want on the line "Confirm button" |
| The pointer does not move on the island map (GKD Pixel 2 and other handhelds without sticks) | Hold R2 while the port starts and set "Analog sticks" to No |
| The game is slow or uneven | Set "Frame limit" to 30. This makes it steadier, not faster |
| The sound stutters | Set `audio_buffer=4096` in `ports/intothebreach/conf/port_settings.txt` and start the game again. Sounds then come a little later. Some firmwares, such as NXRedux, ignore this: the line `sound received` in `error.txt` shows the size in use. If it still stutters, send the [logs](#logs-to-send) |
| The image is sideways (GKD Pixel 2) | Update KNULLI to Scarab (2026-05) or newer |

## Logs to send

Copy these **before you start the game again**, because each start empties `log.txt`:

1. `ports/intothebreach/log.txt`
2. `error.txt` and `log.txt` in `ports/intothebreach/conf/Library/Application Support/IntoTheBreach`. `error.txt` holds the port's debug log
3. The file starting with `device_info_`: in `system` on `SHARE` (KNULLI), `/storage` (ROCKNIX) or `/root` (muOS)

The debug log is on by default for now and stays small. It names the sound and video drivers, what the game asks the system for, and errors. Besides folders on the card it holds nothing about you.
To turn it off, add the line `export ITB_SHIM_LOG=0` to `Into the Breach.sh`, below the line that starts with `export ITB_SETTINGS`.

## Update or remove

Your saves and settings are in `ports/intothebreach/conf`. Back up this folder first.

- **Update:** install the new zip the same way as before. Your game files, saves and settings are kept. After an update from 1.2.93 the settings screen opens once, because two settings have changed.
- **Manual update on a Mac:** Finder's "Replace" **deletes your saves and the game**. Choose "Merge", or use PortMaster instead.
- **Remove:** in PortMaster, choose Manage Ports, "Into the Breach", Uninstall. This also deletes the game files and saves.
