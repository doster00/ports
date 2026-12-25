# Kynseed (Linux ARM handhelds)

Kynseed by PixelCount Studios, running its own Windows/.NET code on Mono. Port: doster00. **The game is not included.**

## Installing
1. Copy `Kynseed.sh` and the `kynseed` folder to `ports` on the card.
2. Put your GOG installer (`setup_kynseed_*.exe`, version 1.3.2.14761) or the installed game's files in `ports/kynseed/gamedata`.
3. Launch it. The first launch prepares the game (a few minutes, 1.5 GB free). You can delete the installer afterwards.

Needs aarch64, OpenGL ES 3.0 and PortMaster's `mono-6.12.0.122-aarch64` runtime.

## Menu: updates and log
The port opens a small menu: **start the game**, **update the port**, **send the log**. Updates are complete packages downloaded from
`github.com/doster00/ports`; they replace only the port's files, never the game, the saves or `port.env`. A new version never needs older patches.
Opening the menu checks that page for a new version. "Send log" sends the port's logs, its file list, and the console's model, system and memory
to the port's author, only when you choose it; it answers with a code to quote when you report the problem. If it cannot be sent, the text stays
in `ports/kynseed/report.txt`. To skip the menu, put `export KYN_NOMENU=1` in `port.env`.

## Notes
- Buttons are read as an Xbox pad. Select+Start quits (progress since the last save is lost).
- Saves: `ports/kynseed/gamedata/Saves`.
- The game shows "MODDED" next to its version: it noticed that its program files were adapted. The originals are kept in `gamedata/original`.
- Optional settings in `port.env`: `KYN_TEX_MB`, `KYN_SFX_MB` (memory for textures and sounds, in MB), `KYN_HALF=0` (full-size internal
  rendering on 640-wide panels). An empty file `keepes` keeps EmulationStation open while playing.
- Screen: the picture turns by itself on portrait panels. If it still comes out wrong, put `export KYN_ROTATE=270` (portrait panel, turned the
  wrong way) or `export KYN_ROTATE=180` (upside down) in `port.env`; the line `[kyn] screen` in `log.txt` says what the system reported.
- Problems: `log.txt` (last three runs), `setup.txt` and `menu.txt`.

## Third-party code (licences in `licenses/`)
MonoGame 3.7.1 (MS-PL; modified, sources with the port), Mono.Cecil (MIT), libdeflate (MIT), DejaVu fonts (menu).
