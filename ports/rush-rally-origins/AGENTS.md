# rush-rally-origins — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas).
Responda em português (pt-BR).

## O port
- Jogo / versão / loja: Rush Rally Origins 1.121 (Android, `brownmonster.app.game.rushrallyremastered`); APK do usuário
  = repack APKVISION "mod" em `C:/Users/usuario/Downloads/rush-rally-origins-mod_1.121-apkvision.apk` (só estudo).
- Engine e build: motor próprio C++ (NativeActivity + native_app_glue embutido), `libRushRallyRemastered.so` arm64,
  GLES 2, OpenSL ES, assets `.cpu/.gpu` dentro do APK (394 MB). `libaaaaaaaa.so` (injeção do repack) é ignorada.
- Rota: loader próprio em `src/` (ELF loader + bionic→glibc + NDK falso + JNI falsa), SDL2/KMSDRM direto.
  O esqueleto NextOS gerado pelo Codex ficou em `src-nextos-orig/` só como referência (era do Syberia).
- Console alvo: RG43H Pro (1024x768, dArkOS Debian 13, glibc 2.41).
- Dados do jogo: WSL `~/rush-rally-origins-work/gamedata` e no cartão `ports/rushrally/gamedata` (nunca distribuir).
- Build: `scripts/build.sh` no WSL (gcc aarch64 + sysroot `~/nsmbw/sysroot-trixie-arm64` com SDL2 2.32.4 do Debian).
- Teste: `scripts/run-test.sh` copiado para o console (para ES, captura, religa ES, zera volume).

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
