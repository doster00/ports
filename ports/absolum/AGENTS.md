# Absolum — instruções para agentes

Hub da base: `D:/Projetos/claude`. Se ainda não leu, leia `D:/Projetos/claude/AGENTS.md` (regras e receitas). Responda em pt-BR.

## O port
- Absolum Switch v655360 (AArch64, FNA/NativeAOT, renderizador FNA3D NVN), alvo RG43H Pro.
- Dump fornecido pelo usuário em <Downloads>/abs_out. Dados e derivados ficam locais.
- O experimento NextOS mede a inicialização. O host DroidPlay/Vulkan usa o perfil local em profiles/0100A83022A22000.

## Retomar
1. Leia STATUS.md e o log em experiments/.
2. Os scripts de preparo, build e teste ficam em scripts/.
3. Para testar no console, siga D:/Projetos/claude/port-knowledge/TESTE-NO-CONSOLE.md.

## Ao terminar
Registre o resultado (com evidência) no arquivo de estado desta pasta — crie `STATUS.md` a partir de `D:/Projetos/claude/tools/handheld/STATUS.template.md` se não houver —, atualize a linha deste port em `D:/Projetos/claude/port-knowledge/PORTS.md` e publique lições gerais em `D:/Projetos/claude/port-knowledge/entries/`.
