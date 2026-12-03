# 9 Kings — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas). Responda em pt-BR.

## O port
- O que é: Port do 9 Kings pelo APK (apkvision 1.0.8, só estudo) com o loader unity6-gles3 do portgen. A versão Steam é Unity 6000.3.8f1 IL2CPP (sem rota no pmunity).
- Rota: APK Unity IL2CPP + portgen `unity6-gles3`
- Console: R36S e RG43H testados (mesma queda)
- Estado (01/12/2026): cai com SIGSEGV em libunity.so+0x6fa5c4 logo após "RenderGraph is now disabled" e erro em _CameraColorAttachmentA; no RG43H sobrava 1,1 GB → não é RAM. Ver STATUS.md.
- Nunca distribua dados do jogo; peça o jogo de novo se a pasta não o tiver (dados apagados em 23/11).

## Retomar
1. Estado atual: `STATUS.md`. Diário: `C:/Users/usuario/.claude/projects/d--Projetos-claude/memory/9kings-port.md`.
2. Sintoma novo? `D:/Projetos/claude/port-knowledge/INDEX.md`. Teste no console: `D:/Projetos/claude/port-knowledge/TESTE-NO-CONSOLE.md`.

## Arquivos
| Caminho | Conteúdo |
|---|---|
| `9kings-port.zip` | pacote sem dados do jogo |
| `apk-analyze.json, apk-plan.json` | saída do apkport |
| `port-check.txt` | pmunity: sem rota para a versão Steam |
| `tests/r36s/launch-*.log` | logs do crash |

## Lições da base que se aplicam
- `D:/Projetos/claude/port-knowledge/entries/protecao-e-licenca.md`

## Próximo passo
ver STATUS.md (achar quem desliga o RenderGraph). APK de estudo em apk-study/.

## Ao terminar
Registre o resultado (com evidência) no arquivo de estado desta pasta — crie `STATUS.md` a partir de `D:/Projetos/claude/tools/handheld/STATUS.template.md` se não houver —, atualize a linha deste port em `D:/Projetos/claude/port-knowledge/PORTS.md` e publique lições gerais em `D:/Projetos/claude/port-knowledge/entries/`.
