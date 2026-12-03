# dredge — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas).
Responda em português (pt-BR).

## O port
- Jogo / versão / loja: DREDGE 1.5.18 Android (`com.BlackSaltGames.DREDGE`, vc 100518171). APK de estudo = repack APKVISION
  "unlocked" (doster00 compra o oficial da Play se der certo). Nunca redistribuir.
- Engine e build: Unity 2021.3.45f2 **IL2CPP** arm64-v8a + armeabi-v7a, GLES 3.0, Burst, EOS SDK, Firebase; dados fundidos no APK.
- Rota: pmunity rota `apk` (`ua_host64`), worktree `~/gk/pmu-main` (origin/main 2c02e5b1) no WSL. Alternativa descartada por
  ora: portgen `dtr-loader` (loader do Suzy Cube, experimental).
- Console alvo: RG43H Pro (2 GB, 1024x768).
- Onde estão os dados do jogo: `C:/Users/usuario/Downloads/DREDGE-v1.5.18-...apk`, cópia em WSL `~/gk/dredge/in/dredge.apk`.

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
