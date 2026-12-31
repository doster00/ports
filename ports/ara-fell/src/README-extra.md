
## Menu

A small menu opens before the game: start the game, update the port, send the log. An update keeps the game, the saves and `port.env`.
Settings: `port.env` is yours (create it), `defaults.env` is the port's. `export AF_NOMENU=1` in `port.env` skips the menu.

## What was tested

| Screen | Tested |
|--|--|
| 640x480 | R36S: about 60 frames per second in play, 20 minutes without a crash (checked by captures) |
| 720x720, 1024x768, 1280x720 | emulated on a PC only, title and first screens |
| 720x1280 portrait panel | not tested |

Only the start of the game was played. Sound and the feel of the buttons were not checked by a person yet. Port by doster00.
