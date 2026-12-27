# primalplanet — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas).
Responda em português (pt-BR).

## O port
- Jogo / versão / loja: Primal Planet, Switch 1.0.1 (base 010083A02515A000 v0 + update v65536), dump NSZ do usuário
- Engine e build: Godot 4.4.1 (GDScript compilado, sem C#/GDExtension), renderer "mobile"; todo o jogo está em RomFS/project.pck
- Rota: runtime Godot 4.4.1 Linux ARM64 do PortMaster (`godot_4.4.1.squashfs`) + Westonpack (`headless noop kiosk crusty_x11egl`), `--rendering-driver opengl3_es`; o ExeFS do Switch não é usado
- Console alvo: RG43H Pro (2 GB), dArkOS
- Dados do jogo (nunca distribuir): NSZ em `<pasta-do-jogo>`; NSP/ExeFS/RomFS extraídos em `gamedata/` (`scripts/extract.sh`)

## Retomar
1. Leia `STATUS.md` (estado, evidência, próximo teste).
2. Sintoma conhecido? `D:/Projetos/claude/port-knowledge/INDEX.md`.
3. Teste no console: `D:/Projetos/claude/port-knowledge/DEVICE-TESTING.md`.

## Arquivos desta pasta
| Caminho | Conteúdo |
|---|---|
| `STATUS.md` | estado atual curto |
| `experiments/` | um registro por experimento relevante |
| `src/`, `scripts/` | código e scripts do port |
| `captures/`, `gamedata/`, `build/`, `dist/` | locais, fora do Git |

## Ao terminar
Atualize `STATUS.md`, a linha do port em `D:/Projetos/claude/port-knowledge/PORTS.md` e, se a lição servir a outro jogo,
uma entrada em `D:/Projetos/claude/port-knowledge/entries/`.
