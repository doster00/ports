# bo-teal-lotus — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas).
Responda em português (pt-BR).

## O port
- Jogo / versão / loja: Bō: Path of the Teal Lotus, GOG Windows 1.2.7 (90149).
- Engine e build: Unity 2022.3.0f1 Mono, PE x86-64, D3D11.
- Rota: pmunity Android ARMv7 (last-armhf), D3D11 para GLES3 e ASTC.
- Console alvo: RG43H Pro (2 GB), dArkOS.
- Dados locais: instalador em Downloads, extração em gamedata/ e cópia de trabalho em ~/gk/bo-teal-lotus/game no WSL.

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
