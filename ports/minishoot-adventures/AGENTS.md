# minishootadventure — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas).
Responda em português (pt-BR).

## O port
- Jogo / versão / loja: Minishoot' Adventures, Switch 1.0.6 (v393216), NSZ do usuário
- Engine e build: Unity 2022.3.56f1 IL2CPP, NVN
- Rota: Switch NVN → Vulkan pelo host DroidPlay (como Infernax/Chained Echoes); **não usar pmunity** (pedido do usuário)
- Console alvo: R36S (bloqueado por memória, ver STATUS); próximo candidato RG43H
- Onde estão os dados do jogo (nunca distribuir): `gamedata/v393216`, `build/nvn/{patched,spv}`, `build/il2cpp`, cartão `/roms/ports/minishootadventure`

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
