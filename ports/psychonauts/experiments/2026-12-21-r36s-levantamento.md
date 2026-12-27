# Levantamento R36S (<ip-do-console>) - 21/12/2026

Status: **BLOQUEADO na autenticação. Nenhum dado de sistema coletado.**

## O que foi feito

| Passo | Resultado |
|---|---|
| Ping/TCP 22 em <ip-do-console>, .10, <ip-do-console> | sem resposta (timeout) |
| Ping/TCP 22 em <ip-do-console> | responde na porta 22 (SSH) |
| Chave de host de <ip-do-console> | **mudou** em relação ao `known_hosts` do PC (aviso de host identification changed). Aceita apenas num arquivo temporário (`~/.ssh/r36s_1.7_known_hosts_tmp`); o `known_hosts` principal não foi alterado. |
| Login por chave (BatchMode) | recusado (publickey) |
| Login por senha, com a senha padrão do dArkOS registrada em DEVICES.local.md | **recusado** (AuthenticationException) |

Não houve identificação do modelo (`/proc/device-tree/model`) porque não entrei no sistema. Portanto **não é possível confirmar que <ip-do-console> é o RK3326**; o usuário disse que é o R36S, e a mudança de chave de host sugere reinstalação ou troca de sistema.

Nenhum comando de escrita foi executado. ES, volume, governor e pacotes não foram tocados. Nenhuma senha foi impressa ou gravada.

## Próximo passo (precisa do usuário)

1. Confirmar a senha atual do usuário `ark` no R36S (a padrão foi recusada), ou
2. Autorizar a chave pública do PC em `~/.ssh/authorized_keys` do R36S.

Depois disso, rodar o levantamento completo (script já preparado em `scratchpad`, lista de comandos somente leitura: uname, os-release, glibc, memória/zram, CPU/devfreq, libmali/EGL/GLES, extensões via strings, SDL2/KMSDRM, OpenAL/ffmpeg, armhf, /roms, gamecontrollerdb, térmica).

## Pendências para o port Psychonauts (a preencher)

- glibc alvo: pendente
- GLES / extensões (DXT, BGRA, clip control): pendente
- SDL2 / KMSDRM: pendente
- ffmpeg / libavcodec: pendente
- OpenAL: pendente
- RAM livre: pendente
