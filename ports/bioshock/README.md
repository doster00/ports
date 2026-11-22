# BioShock (correção do port do PortMaster)

| | |
|---|---|
| Estado | **parcial** |
| Aparelhos | RG52 Mini (RG43V previsto) |
| Como funciona | script que corrige o port BioShock do PortMaster (loader de IPA iOS) |
| O jogador fornece | o port BioShock do PortMaster e a IPA do jogo |
| Terceiros (não inclusos) | o port do PortMaster |
| Licença do que está aqui | nosso script |

Corrige dois erros: "Setup failed" (`rm -rf` em exFAT) e "AddressUnavailable" (roda o loader pelo `ld-linux-armhf` e baixa `vm.mmap_min_addr` durante o jogo). O setup completa no RG52; falta confirmar o jogo na tela. RG43V não testado.

Nenhum arquivo do jogo está nesta pasta.
