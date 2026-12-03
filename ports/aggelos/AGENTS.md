# aggelos — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas).
Responda em português (pt-BR).

## O port
- Jogo / versão / loja: Aggelos 1.0.2, Nintendo Switch (NSP base + atualização; estudo, nunca distribuir)
- Engine e build: Clickteam Fusion (`SwitchRuntime.nss`), OpenGL/EGL da NVIDIA embutido (não NVN)
- Rota: NSO originais sobre o runtime NextOS/PortCompat do 20XX (GPL3, `src/nextos`) + ajustes do Aggelos (`src/agg`, âncoras em `src/tools/build.py`)
- Console alvo: RG43H (depois R36S)
- Dados do jogo (nunca distribuir): `gamedata/switch/aggelos`, `build/guest/*.seg`; gerar com `scripts/wsl/preparar.sh`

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
