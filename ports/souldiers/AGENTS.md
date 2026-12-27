# souldiers — instructions for agents

Knowledge base hub: `D:/Projetos/claude`. If you have not read it yet, read `D:/Projetos/claude/AGENTS.md` (rules and recipes).
Reply in the user's language.

## The port
- Game / version / store: Souldiers, GOG Windows build 85858
- Engine and build: Unity 2019.4.32f1 Mono, D3D11, Addressables
- Route: pmunity `android` armv7 (tag `last-armhf`)
- Target console: R36S. Volume always 0 during tests
- Where the game data lives (never distribute): WSL `~/gk/souldiers-gog`; `build/Souldiers_Data.tar`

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

Update `STATUS.md`, the port's line in `D:/Projetos/claude/port-knowledge/PORTS.md` and, if the lesson serves another game,
an entry in `D:/Projetos/claude/port-knowledge/entries/`.
