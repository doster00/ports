# Diablo II RUS no dArkOS — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas). Responda em pt-BR.

## O port
- O que é: Patch que faz o port KNULLI/muOS (Wine 4 armhf + libd2game ARM + Westonpack) rodar no dArkOS.
- Rota: Wine armhf + Weston headless + apresentador SDL
- Console: RG52
- Estado (29/11/2026): roda (usuário viu); controles ruins → deixado de lado.
- Nunca distribua dados do jogo; peça o jogo de novo se a pasta não o tiver (dados apagados em 23/11).

## Retomar
1. Diário detalhado: `~/.claude/projects/d--Projetos-claude/memory/diablo2-rus-rg52.md`.
2. Sintoma novo? `D:/Projetos/claude/port-knowledge/INDEX.md`. Teste no console: `D:/Projetos/claude/port-knowledge/DEVICE-TESTING.md`.

## Arquivos
| Caminho | Conteúdo |
|---|---|
| `diablo2-rus-darkos-patch.zip` | port-env.conf, exitwatch-d2.py, LEIA-ME, opcional-ingles |
| `patch/` | fonte do patch |

## Lições da base que se aplicam
- `D:/Projetos/claude/port-knowledge/entries/wine-on-darkos.md`
- `D:/Projetos/claude/port-knowledge/entries/select-start-exit.md`
- `D:/Projetos/claude/port-knowledge/entries/exfat-sd-card.md`

## Próximo passo
nenhum; serve de modelo para jogos via Wine.

## Ao terminar
Registre o resultado (com evidência) no arquivo de estado desta pasta — crie `STATUS.md` a partir de `D:/Projetos/claude/tools/handheld/STATUS.template.md` se não houver —, atualize a linha deste port em `D:/Projetos/claude/port-knowledge/PORTS.md` e publique lições gerais em `D:/Projetos/claude/port-knowledge/entries/`.
