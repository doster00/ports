# pipistrello — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas).
Responda em português (pt-BR).

## O port
- Jogo: Pipistrello and the Cursed Yoyo, edição Nintendo Switch original. Build a confirmar.
- Engine e build: pendentes de triagem do ExeFS/RomFS.
- Rota candidata: NSO AArch64 em host Linux ARM64. Escolha da API em STATUS.md.
- Console alvo: RG43H Pro (dArkOS, Mali-G52, 2 GB).
- Dados privados: gamedata/exefs/ e gamedata/romfs/.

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
