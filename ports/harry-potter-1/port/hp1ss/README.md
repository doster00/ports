# Harry Potter and the Sorcerer's Stone for Linux handhelds

Native ARM64 recompilation of the original **Xbox** version: no emulator. Port by **doster00**.

**Version: @VERSION@.** This is an early test version. Keep a copy of `saves` before updating.
Please use **Send log** in the menu when something goes wrong: the log says where the game stopped.

## What you need
- Your own disc image of the **USA Xbox** version (`.iso`, unmodified, full disc or game partition only).
- A 64-bit system with glibc 2.38 or newer (dArkOS), OpenGL ES 3.2 and about 1 GB of RAM.
- 2 GB free on the card, besides the image. A full disc image is 7.3 GB, so the card must be exFAT, ext4 or btrfs.

Copy the `.iso` to `ports/hp1ss/gamedata/` and launch the game. The **first launch** copies the game's files out of the image, with a
progress bar. After that the `.iso` can be deleted from the card.

## Controls
| Console | Xbox |
|---|---|
| A, B, X, Y | A, B, X, Y |
| L1 / R1 | white / black |
| L2 / R2 | left / right trigger |
| Left / right stick | sticks |
| Start / Select | Start / Back |
| Select + L3 | frame counter on/off |
| Select + Start | quit |

Saves are in `ports/hp1ss/saves`.

## Speed
The game logic always runs at its original 25 steps per second and the picture is interpolated between them: when the console draws
fewer frames the game does not slow down. Options are in `port.env.example`.

## Screens
@SCREENS@

## Menu
A small menu opens before the game: **Start game**, **Update port**, **Send log** and language. With no controller it starts the game on
its own after a few seconds. To skip it, add `export HP_NOMENU=1` to `port.env`.

## Credits
- [XboxXBERecomp](https://github.com/TGP482/XboxXBERecomp) (MIT), by TGP482: x86 translator and Xbox runtime
- Linux/ARM64 host, OpenGL ES renderer and package: doster00
- Menu font: DejaVu Sans (see `licenses/DejaVu.txt`)

Harry Potter and the Sorcerer's Stone belongs to its owners (Electronic Arts, Warner Bros.). No disc files are included.
