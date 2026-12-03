# re1-hd — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas).
Responda em português (pt-BR).

## O port
- Jogo / versão / loja: Resident Evil HD Remaster (2015), `bhd.exe` Steam Windows 32 bits.
- Engine e build: engine própria Capcom (D3D9), x86 32 bits.
- Rota: recompilação estática (RE1-Remake-Recomp / Recomp-Framework da NightSight) + runtime Linux GLES/SDL2 a escrever.
- Console alvo: RG43H (2 GB).
- Dados do jogo: nenhum ainda. **Só analisado; bloqueio SteamStub — ler STATUS.md antes de tudo.**

## Retomar
1. Leia `STATUS.md` (estado, evidência, próximo teste).
2. Sintoma conhecido? `D:/Projetos/claude/port-knowledge/INDEX.md`.
3. Teste no console: `D:/Projetos/claude/port-knowledge/TESTE-NO-CONSOLE.md`.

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
