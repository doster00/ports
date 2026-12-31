# hp1-xbox — instructions for agents

Knowledge base hub: `D:/Projetos/claude`. If you have not read it yet, read `D:/Projetos/claude/AGENTS.md` (rules and recipes).
Reply in the user's language.

## The port
- Game / version / store: Harry Potter and the Sorcerer's Stone, Xbox USA disc (user's copy)
- Engine and build: own engine (`.hog` archives), D3D8, XDK 5659; `default.xbe` SHA-1 82ecf164...
- Route: static recompilation with XboxXBERecomp + our host (base `hp2-gc`/`fable`; entry `recomp-xbox-d3d8-gles-r36s.md`)
- Target console: R36S
- Where the game data lives (never distribute): WSL `~/hp1/assets`

## Resuming
1. Read `STATUS.md` (state, evidence, next test).
2. Known symptom? `D:/Projetos/claude/port-knowledge/INDEX.md`.
3. Testing on the console: `D:/Projetos/claude/port-knowledge/DEVICE-TESTING.md`.

## Files in this folder
| Path | Contents |
|---|---|
| `STATUS.md` | short current state |
| `experiments/` | one record per relevant experiment |
| `src/`, `scripts/` | the port's code and scripts |
| `captures/`, `gamedata/`, `build/`, `dist/` | local, outside Git |

## When finished
Before handing over: record in `STATUS.md` whether the presentation rotates on a portrait panel (RG52 720x1280) and how the launcher
handles it (`D:/Projetos/claude/port-knowledge/entries/delivery-package-checklist.md`, item "Panel orientation").

The port must run on 640x480, 720x720, 1024x768 and 1280x720: fill in the "Target screens" line of `STATUS.md`
(`D:/Projetos/claude/port-knowledge/entries/target-screen-sizes.md`).

Update `STATUS.md`, the port's line in `D:/Projetos/claude/port-knowledge/PORTS.md` and, if the lesson serves another game,
an entry in `D:/Projetos/claude/port-knowledge/entries/`.
