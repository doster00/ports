# ninjagaiden — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas).
Responda em português (pt-BR).

## O port
- Jogo / versão / loja: Ninja Gaiden: Ragebound, Switch `0100781020710000`, base v0 + update v458752 (cópia do usuário, NSZ)
- Engine e build: Unity 2022.3.62f3 IL2CPP (Dotemu), NintendoSDK 19.3.15, NVN, áudio Wwise, `subsdk0` = multimedia
- Rota: NSO original + runtime NextOS NVN→GLES + tradutor Maxwell→GLSL ES (a mesma do Pipistrello; base em `src/ng-nx`)
- Console alvo: RG43H Pro (2 GB, 1024x768)
- Dados do jogo (nunca distribuir): `gamedata/` (NSP, NCAs, `exefs/`, `romfs/` mesclado, `romfs-base.img`)
- Referência de defeitos do tradutor: `D:/Projetos/ports/pipistrello` (rodar lá antes de culpar o jogo novo)
- Plano de trabalho autônomo: `PLANO-NOITE.md`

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
