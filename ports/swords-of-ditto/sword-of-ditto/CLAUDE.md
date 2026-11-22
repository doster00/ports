# Projeto: port de The Swords of Ditto para o PortMaster

Responda em português (pt-BR).

**Antes de qualquer coisa, leia [HANDOFF-swordsofditto.md](HANDOFF-swordsofditto.md).** Ele tem o estado completo do projeto: o que já foi verificado, o design do port, qual loader usar, o bloqueio de memória e os próximos passos.

## Regras que valem sempre
- O pacote do port **não leva** APK, OBB, `game.droid` nem o `libyoyo.so` da Devolver. O jogador fornece os arquivos do próprio aparelho Android. Nada que possa gerar problema de pirataria.
- **Nada do "nextos"** neste port (a pasta `oooold` no cartão SD é de outro projeto). Usar só ferramentas e padrões oficiais do PortMaster.
- O objetivo é distribuição oficial no PortMaster-New: cuidado extra com `port.json`, README, controles e licenças.
- Não faça commit, push nem PR sem o usuário pedir.
- Antes de aceitar uma chave SSH nova do aparelho, confirme com o usuário. A senha do SSH não está em nenhum arquivo: peça ao usuário.

## Arquivos desta pasta
- `HANDOFF-swordsofditto.md`: contexto completo.
- `ref/gmloadernext.aarch64.downwell`: o loader do Downwell (962 KB), o que funciona com este runner. Fonte: `ports/downwell/downwell/gmloadernext.aarch64` em PortsMaster/PortMaster-New.

## Situação em uma linha
O port monta o `game.port` e o loader inicia o runner, mas o aparelho de teste (960 MB de RAM) mata o jogo por falta de memória ao ler o `game.droid` de 912 MB. Swap e zram não resolvem. O próximo passo é encolher o `game.droid` pelo caminho oficial (`patchscript` com `gmtoolkit`), e depende do aval do usuário.
