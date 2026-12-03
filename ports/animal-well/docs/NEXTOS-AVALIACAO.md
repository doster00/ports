# Ports Switch da NextOS — o que aproveitar no nosso Animal Well (01/12/2026)

Analisados (em Downloads, extraídos só no scratchpad, nada executado): `terminator2d.zip` (Terminator 2D: NO FATE 1.0.7) e
`Mighty Morphin Power Rangers - Rita's Rewind - Universal - V7 0.1.2.zip`. Nenhum dos dois traz jogo nem chaves (procurei `header_key`/`titlekek`/
`key_area_key` com valores: nada). Framework declarado GPL-3.0 (NextOs-Ports), NXSplash MIT; o NXExtract tem repositório próprio MIT
(github.com/NextOs-Ports/NXExtract), mas o README público só fala de dados Android. O runtime Switch (nxrun/nxinput) não tem código público encontrado.

## O que eles são

| Peça | Terminator 2D | Rita's Rewind |
|---|---|---|
| Execução do jogo | `terminator2d-nextos` (2,9 MB, aarch64): roda o código ARM64 original ("ENTER original rtld … guest TLS virtualized", traps de TLS contados), **NVN → GLES2** | `rr-v7-launch` + `ritas-rewind-nextos` |
| Preparo no aparelho | NXExtract com `extractor.json` (receita: arquivos esperados, tamanho, magic, hooks transacionais com checkpoint) e Python 3.13 privado | `nxrun.plan`: 28 passos retomáveis (cada ferramenta com sha256), Python 3.12 privado com `cryptography`, `lz4`, `zstandard`, `numpy`, `etcpak` |
| Decifrar NSP | — | `preparers/program/extract_code.py`: NCA header AES-XTS, title key do ticket comum, key area, seção AES-CTR, PFS0 verificado — tudo do `prod.keys` do usuário (aceita `keys.zip`, NSZ) |
| Tela de preparo | `nxsplash-nextos`, `nxextract-ui` | idem (`prepare-screen-protocol=nxextract-ui/1`) |
| Controle | SDL (`HID_SDL_INIT_FAILED`) | `libnxinput` + `NEXTOSCONTROLLERS.gptk` (ações semânticas, `FACE_LAYOUT = auto`), `SDL_GAMECONTROLLERCONFIG` |
| Imagem | SDL kmsdrm + EGL/GLES2 do firmware; ajustes por RAM (< 900 MiB = páginas de textura sob demanda) | `libnxvideo_sdl` |

**Achado principal:** o binário do Terminator 2D já contém código para Animal Well (`AW_RELEASE=1` no `adapter-env.sh`; `AW_DEPTH_CLAMP gles2=clip`,
`AW_FLOAT_*`, `AW_AUDIO_*`, `AW_HID_STUB`, `AW_AOC_STUB`, `AW_PROFILE`, `AW_DRAW_SETUP`). Ou seja, a NextOS tem ou está fazendo um Animal Well de
Switch no mesmo runtime GLES2. Em 01/12 não há release pública dele (releases páginas 1–2 e `ports-switch/` só com cotm-switch e ritas-rewind; "coming soon").

## O que trazer para o nosso

1. **Preparo no aparelho para a distribuição** (o plano de `SWITCH-RETOMADA.md` seção 6): o modelo deles confirma o desenho — `gamedata/` com
   base + update + `prod.keys` (ou `keys.zip`), passos retomáveis com checkpoint, tela de progresso. O `extract_code.py` mostra que decifrar o ExeFS
   em Python com `cryptography` basta (sem hactool nem .NET para esse passo). Para os shaders ainda precisamos do `dmsh_xlate` (.NET) — ou traduzir
   no PC. Reaproveitar ideias, não código: o framework é GPL-3.0 e o nosso repositório `doster00/ports` também é GPL-3.0, mas o DroidPlay é MIT;
   se copiarmos código deles, a camada inteira passa a GPL-3.0 (conferir antes).
2. **Controle por SDL GameController** em vez de códigos evdev fixos: o gamecontrollerdb do firmware já sabe a posição dos botões em cada aparelho
   (RG43H, RG43V, R36S) e o usuário pode remapear. Resolveria de vez o tipo de erro de A/B que tivemos (`FACE_LAYOUT=auto` é a mesma ideia).
3. **Ajustes por memória** (`MemTotal` < 900 MiB → modo econômico) se um dia formos para RG43V/R36S.
4. **Perfil de CPU por thread embutido** (`AW_PROFILE … guest0..3`, `GUEST_PROFILE`): mesma ideia que precisamos para o desempenho.

## O que não muda

- Nosso runtime (DroidPlay → Vulkan) e o deles (GLES2) são caminhos diferentes. O deles com GLES2 é uma referência de desempenho: se a NextOS
  lançar o Animal Well, comparar fps no mesmo RG43H antes de investir muito no nosso replay Vulkan.
- Nada deles foi executado no nosso console.

## Adendo — Bloodstained: Curse of the Moon 1.0.7 (`cotm-switch-1.0.7.zip`, 01/12/2026)

- Runtime próprio por jogo (`cotm-switch-nextos`, 730 KB): loader AArch64 + **NVN → GLES2** + PCM + SDL2; framework **`nxgl-v0.3.9`**
  (commit `26d55def…`) e launcher `nxbootstrap-v0.8.7`. Validado no dArkOSRE com **Mali-G31** (classe R36S). Heap de 500 MiB com pool gráfico
  de 308 MiB e nova tentativa de reserva só após ENOMEM (para caber em pouca RAM).
- O README diz que as fontes GPL (port, framework de build e de pacote) vão "ao lado do ZIP" em três `.tar.gz` (sha256 no README/`*-SOURCE-COMPANION.json`),
  mas **a release pública `cotm-switch-v1.0.7` só tem `cotm-switch.zip`** e a pasta `ports-switch/cotm-switch` só README/INSTALLATION/screenshot
  (conferido com `gh` em 01/12). Pela GPL-3.0 a fonte correspondente pode ser pedida a eles; o framework tem origem num repositório privado
  (`NextOs-Ports/nextos_ports_android`).
- Aproveitável já: `nxextract/helpers/nxextract_switch.py` (NSP → NCA → NSO em ~450 linhas, LZ4 próprio, verificação IVFC/PFS0) e
  `nxextract_switch_crypto.py` (AES pela libcrypto do sistema via ctypes, sem pacote Python) — modelo do preparo no aparelho sem .NET para extrair.
- Não aproveitável: o preparo de shaders do CotM converte **texto GLSL** que o jogo traz para GLSL ES 1.00; o Animal Well traz BNSH (binário Maxwell),
  então continua precisando do tradutor do Ryujinx.

## Adendo — "nxgl" no GitHub (01/12/2026)

- `nxgl` é a camada gráfica comum de **todos** os ports NextOS (Android inclusive): janela SDL/EGL/GLES, contexto compartilhado e política de
  apresentação ("frame proof"). A tradução NVN → GLES2 dos ports Switch é feita por cima dela, no runtime de cada jogo.
- A busca de código no GitHub acha `nxgl` só nos README do catálogo (`ports-android/{titansouls,namelesscat,sallyface,fp2,partyhard,chrono,kotor,...}`);
  os `src/` e `vendor/nxgl/` que eles citam ficam em repositórios por port que **não são públicos** (ex.: `NextOs-Ports/titansouls-nextos` → 404).
  A organização só tem 2 repositórios públicos: `nextos-universal-ports` (catálogo) e `nier-decomp`.
- Titan Souls (o `.7z` traz APK + OBB — repack, só estudo): port Android ARMv7, nada para o Animal Well; lição do FMOD/`cpuinfo` foi para a base
  (`entries/loader-so-android-bionic-glibc.md`).

## Adendo — como o runtime deles traduz shaders (01/12/2026)

Binário do Terminator 2D (nomes de função preservados): shaders do Switch **pré-traduzidos para GLSL ES 1.00** e embutidos como texto (134, de Mega Man e
T2D), fragment em `mediump`. Detalhes e scripts no diário do experimento ("Mais testes de desempenho e o método da NextOS"). No nosso Vulkan, FP16
(`RelaxedPrecision`) não deu ganho. Bloodborne (outro port deles, citado no Discord com `nxgl`): em Downloads, ainda não analisado.

