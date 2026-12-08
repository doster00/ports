# gunbrella — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas).
Responda em português (pt-BR).

## O port
- Jogo / versão / loja: Gunbrella (Switch, base v0 + atualização v327680 = 1.0.5), NSZ do usuário em `<Downloads>/Gunbrella [NSZ]`.
- Engine e build: GameMaker YYC já AArch64 (`main` = runner + jogo, build-id `2dfd1b34…`), `subsdk0` = `opengl` (EGL + GLES via `eglGetProcAddress`), **não NVN**.
- Rota: Switch NSO nativo sobre o runtime NextOS/20XX (GPL3), base copiada do `crypt-custodian` (mesma família; ver também `welldweller`).
- Console alvo: R36S (ark@${CONSOLE_IP}, 1 GB, Mali-G31).
- Dados do jogo (nunca distribuir): `gamedata/switch/{ExeFS,romfs,romfs.section}`, `build/guest`; no aparelho `/roms/ports/gunbrella/data`.

## Retomar
1. Leia `STATUS.md` (estado, evidência, próximo teste).
2. Sintoma conhecido? `D:/Projetos/claude/port-knowledge/INDEX.md` (Switch OpenGL: `entries/switch-opengl-runtime-nextos.md`).
3. Teste no console: `D:/Projetos/claude/port-knowledge/TESTE-NO-CONSOLE.md`.

## Arquivos desta pasta
| Caminho | Conteúdo |
|---|---|
| `STATUS.md` | estado atual curto |
| `scripts/wsl/preparar-switch.sh` | NSZ → NSP → ExeFS/RomFS (chaves do console do usuário no WSL) |
| `scripts/wsl/preparar.sh`, `scripts/wsl/build.sh` | `romfs.section` + `build/guest`; compila `build/bin/gunbrella-nx` |
| `scripts/deploy-test.sh` | compila, envia e roda `dist/test/run-test.sh` no R36S (`NOBUILD=1`, `CC_GLSHOT=1`, `AGG_INPUT`, `GB_CLOCKS`…) |
| `scripts/matrix.sh` | matriz de desempenho (240 s por config, espera esfriar) |
| `src/tools/build.py` | substituições ancoradas sobre `src/nextos` (não editar `src/nextos`) |
| `src/cc/gb_shaders.h`, `src/cc/gb_diag.h` | ajustes dos shaders do jogo; diagnóstico por pass/draw (`GB_FBO_STATS=3`) |
| `experiments/` | registros |
| `captures/`, `gamedata/`, `build/` | locais, fora do Git |

## Ao terminar
Atualize `STATUS.md`, a linha do port em `D:/Projetos/claude/port-knowledge/PORTS.md` e, se a lição servir a outro jogo,
uma entrada em `D:/Projetos/claude/port-knowledge/entries/`.
