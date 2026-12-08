# ballxpit — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas).
Responda em português (pt-BR).

## O port
- Jogo / versão / loja: BALL x PIT (Devolver), APK 1.308 repack APKVISION "unlocked"
- Engine e build: Unity 6000.0.62f1 IL2CPP arm64, FMOD
- Rota: APK Unity IL2CPP (`unity6-gles3`, portgen). Port gerado em `BALL x PIT/port`, zip em `dist/`; não testado.
  PairIP é aviso: distribuímos só a estrutura, o APK é de quem o fornece (decisão do usuário, 06/12/2026)
- Console alvo: R36S (pedido); RG43H seria mais folgado
- Onde estão os dados do jogo (nunca distribuir): `<Downloads>/BALL-x-PIT-v1.308-unlocked-apkvision.apk`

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
