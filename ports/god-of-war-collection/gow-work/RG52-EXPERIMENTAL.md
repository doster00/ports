# Adaptação experimental do God of War Collection para RG52 Mini

Original: runtime ARM32 do pacote V7 v1.3.0, SHA-256 `957345a03b5ff196184f60beae6abe21fda5c669ba97bd49f04f5a7d4dbd41e7`.

A cópia experimental substitui exclusivamente a constante de comparação `Mali-G31` por `Mali-G52` em 0x1fdc64. Isso seleciona o caminho GLES3 de G31 para um G52. Não altera a identificação retornada pelo driver, o jogo nem o driver instalado. O gerador `make-experimental.py` verifica hash e bytes originais antes de produzir a cópia.

IMPORTANTE: hashes de provas e textos G31 embutidos no executável continuam sendo referências do autor para G31. Sua presença no log modificado NÃO constitui validação do G52. Este teste estende experimentalmente uma hipótese de compatibilidade entre GPUs Bifrost; não é uma atualização oficial certificada do runtime.

Evidência no RG52 em 13/11/2026: a falha fatal inicial de depth desapareceu, criação de depth/stencil de 24/8 bits prosseguiu, frames de eboot.bin foram apresentados a aproximadamente 30 fps. Captura de tela inicial em 1280x720 confirmou pixels reais. O usuário selecionou GoW1 durante o teste: o runtime carregou `GOW1.self`, apresentou frames a aproximadamente 19,6–20 fps com lógica próxima de 30 fps e iniciou reprodução de vídeo Bink. O teste de três minutos terminou por `timeout` (exit 124, SIGTERM), não por nova falha GXM. Isso ainda não comprova partida prolongada de GoW1/2, equivalência dos shaders, som audível ou saves.

Atalho separado: `God of War RG52.sh`. Mantém launcher/runtime original intactos. O wrapper roda numa unidade systemd própria e restaura o EmulationStation ao sair. Configurações e dados originais pertencem ao usuário; saves usam a mesma pasta do port.

Logs da adaptação: `gow-collection-vita/.runs/rg52/log.txt`. O arquivo `NEXTOSSETTINGS.txt` continua responsável pela preferência de proporção.

O atalho instalado usa `--timeout 0`, sem o limite do teste inicial. Sintaxe dos scripts verificada com `bash -n`; serviço `gow-rg52.service` confirmado ativo com o runtime e `--timeout 0`. O wrapper permite os retornos não zero do `control.txt/get_controls` durante a inicialização, como os launchers convencionais do PortMaster, mantendo tratamento de falhas para a execução principal.
