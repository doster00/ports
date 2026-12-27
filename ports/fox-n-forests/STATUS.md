# FOX n FORESTS: estado (18/12/2026)

**Roda no R36S com a cópia GOG Linux: menu, introdução, vila e primeira fase com imagem correta por captura. Ainda lento
(13-17 fps nas fases).** Falta o usuário confirmar imagem, som, controle e saves. Rota: pmunity `android` armv7 (`last-armhf`).

## Cópias
- **GOG Linux (a usada):** `fox_n_forests_1_0_77365.sh`, sha256 758876918f7082418b0f412b24bf416c3194de1d5ca1bcede758fc39f87dcf2e.
  Sem DRM (`experiments/elf-bind-check-gog.txt`); no código do jogo só `RestartIfNecessary`, sem checagem de licença.
- Steam Windows e Linux (depot 603404): bloqueadas, executável com wrapper de DRM (entrada em `.bind`). Não usar.

## O que foi feito
- Unity 5.6.4p2 Mono 2.6. O pmu recusava a versão (exigia 4 dígitos): `src/pmunity-unity5.patch`, `scripts/pmu-build.sh` (~/gk/pmu-fox).
- `src/pmu-port/hooks/post_convert.sh`, dois ajustes de mesmo tamanho no `Assembly-CSharp.dll`, com hash conferido:
  1. saves: o jogo lançava "Platform not supported" no Android e ficava em tela preta; passa a se ver como Linux (byte 424873);
  2. texturas de renderização: mínimo de 1920x1080 em qualquer tela; piso 1,0 -> 0,1 (byte 433970), 640x360 no R36S.
- Setup completo no R36S: 36-40 s.

## Medições no R36S (mesmo roteiro, volume 0)
| Teste | Vila | Memória |
|---|---|---|
| t2, texturas 1920x1080 | 12-14 fps | 289 MB RSS no máximo |
| t3, texturas 640x360 | 16-17 fps na conversa, 13-14 fps parado na vila | 216 MB |
GPU no t2: 53-56 ms por quadro, ~50 ms nas duas etapas 1080p (`captures/fox-trace/log.txt`). Depois da correção o fps quase
não subiu: há outro gargalo, provavelmente CPU. **Ainda não medido.**

## Doador (pendente para distribuir)
O pacote de teste usa `~/fox/donors-teste`, montado com os arquivos do instalador oficial Android 5.6.4p2: **só para teste local**.
O definitivo sai de `scripts/build-donor.ps1`, que parou porque o editor 5.6 pede ativação de licença pela conta do usuário.

## Próximo passo
Perfil de CPU na vila: `scripts/run-test.sh 130 prof "105" "28:a 38:a 50:a 65:a 80:a 95:a" "UA_PROF=500 UA_PROF_START=105"` e `scripts/profsum.sh`.
Suspeita a conferir: física com passo de 20 ms (a 60 ms por quadro roda 3 vezes por quadro). Scripts: `scripts/package.sh` (monta), `scripts/r36s-setup.sh`, `scripts/run-test.sh` (testa e traz capturas).
`setup.txt` no console está com `keep_installers=1`, para refazer o setup sem reenviar o jogo.
