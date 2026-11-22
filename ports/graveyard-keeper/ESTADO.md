# Graveyard Keeper (GOG Linux) via portmaster-unity — estado em 19/11/2026

Projeto PAUSADO a pedido do Bruno. Nada distribuído. Ler inteiro antes de retomar.

## Rota

- Jogo: GOG Linux 1.405 (`graveyard_keeper_1_405_55214.sh` + 3 DLCs em `C:\Users\bruno\Downloads\Graveyard Keeper GOG Linux\`),
  Unity 2020.3.17f1, Mono (.NET 4.x), shaders glcore. O APK (1.129.1, 2018.2.2f1 IL2CPP) foi descartado: sem DLLs, sem asmpatch.
- pmunity (https://github.com/wild1walker/portmaster-unity), rota `android` (player armv7 Mono + `ua_host`).
- Clone em uso: WSL `~/gk/portmaster-unity` (commit 5865747). O clone em `portmaster-unity\` aqui no D: tem CRLF e quebra os scripts.
- Jogo extraído (para port check/decompilação): `gog\Graveyard Keeper\`. Código decompilado: WSL `~/gk/decomp/acs` (ilspycmd 9.1).
- Port gerado: WSL `~/gk/ports/graveyardkeeper` (`port.toml` com textures ASTC 4x4 escala 1, `data_path = true`; original em `port.toml.orig`).
- Zip: `graveyardkeeper.zip` (29 MB) aqui e em `~/gk/ports/graveyardkeeper/out/`.

## Como foi construído (o que não é óbvio)

- Doador `donors\donor-2020.3.17f1-mono-armv7.apk` — receita e ajustes em `donors\receita\LEIA.md` (Unity Hub + editor 2020.3.17f1 no
  Windows com licença Personal do Bruno; API 19 + Gradle; sem pacotes extras; `.android` separado por causa do debug.keystore).
- `ua_host`: Docker no WSL (`runtime/build.sh`). Rodar com `sudo su - bruno -c` (grupo docker; `sg` não existe no Ubuntu 26.04).
- `pmu`: a imagem Docker `ua-rust` não vem pronta (precisa de python squashfs/pylibs do PortMaster e roda arm64 emulado). Compilado
  local em `~/gk/target-pmu`: Rust 1.88 (rustup em `~/.cargo`), `g++-aarch64-linux-gnu` 15, alvo `aarch64-unknown-linux-gnu`
  estático (`-C target-feature=+crt-static -C link-arg=-Wl,--allow-multiple-definition`, por causa do libm duplicado). zig não
  serve (astcenc_capi.cpp reimplementa internos da libstdc++). Licenças montadas à mão em `tools/port/out/pmu/licenses`:
  serve para teste, NÃO para distribuir (release deve usar `setup-rs/tools/build_pmu.sh`, musl).
- `asmpatch` arm64: .NET 8 em `~/.dotnet`.
- Comandos para o WSL: sempre por arquivo `.sh` (o `wsl` expande `$` antes da hora).

## Resultados medidos

| | RG43V (963 MB) | RG52 (1968 MB) |
|---|---|---|
| Setup | ok, ~10 min, 918 MB no cartão | ok, 918 MB |
| Texturas | 1027 -> 272 MB (ASTC) | idem |
| Memória do jogo | ~1,0–1,18 GB (RAM ~460 + swap 450–770) | **1,41 GB, sem swap** |
| fps em jogo | inutilizável (swap); console chegou a travar | 24–28 (1ª sessão); 21,3–21,4 parado na frente da casa a 81,7 °C (CPU 1,8 GHz) |
| Carregamento até o menu | muito longo | ~2 min a 4–7 fps (UnityMain no limite da CPU) |

- Censo no menu (RG43V, `UA_DUMP_TEXTURES=req UA_MEM_LEDGER=1`, disparo `touch census.req`): Unity allocated 465 MB
  (reserved 614, 149 ociosos), Mono heap 192 MB (172 usados), texturas só 92,8 MB, PCM 35,8 MB, malloc 64 MB;
  **546 mil objetos** (125 mil GameObjects, 48 mil SpriteRenderers, 33 mil RoundAndSortComponent, 30 mil ChunkedGameObject,
  ~15 mil grama). O jogo mantém o mundo inteiro carregado desde o menu.
- Conclusão RG43V: o jogo precisa de ~1,4 GB; 1 GB é inviável sem patch grande (streaming do mundo, 1–2 semanas, risco alto).
  Testado e descartado: `memorysetup-*` (não existe no 2020.3.17), GC do Mono (`GC_FREE_SPACE_DIVISOR=8
  GC_FORCE_UNMAP_ON_GCOLLECT=1`, sem ganho), resolução de tela (~12 MB). Texturas `lowmem_scale 0.5` dariam ~65 MB (pixel art
  borrada, só com aprovação).
- A/B no RG52 (mesmo ponto, parado): `UA_AUDIO_RATE=24000` + `UA_UNITY_ARGS="-job-worker-count 1"` deu 22,3–22,4 contra
  21,3–21,4 de base, mas com chip mais frio (72 °C / 2016 MHz contra 81,7 °C / 1800 MHz): ganho pequeno e não isolado do calor.
  `UA_GFX_JOBS=legacy` não se aplica (só Unity 6). port.env do RG52 restaurado ao padrão.

## Problemas conhecidos

1. **Resolução**: sem a chave PlayerPrefs `settings`, o código (`GameSettings.ApplyScreenMode`) usa 1920x1080 e a imagem fica
   cortada. Correção manual: gravar em `data/shared_prefs/com.pmunity.graveyardkeeper.v2.playerprefs.prefs`
   `s<TAB>settings<TAB>{"res_x":W,"res_y":H}` + `Screenmanager Resolution Width/Height`. `UA_PREFS_DEFAULTS` só aceita inteiros:
   precisa virar hook do setup (ou patch) usando a resolução da tela.
2. **Select+Start não fecha** (RG43V e RG52). SIGTERM fecha o jogo em 2 s (testado), então o `ua_host` está ok; o `gptokeyb2`
   não reconhece a combinação. No RG52 o `HOTKEY` vem vazio do control.txt e o Select (`b8`) está mapeado como `back` e `guide`
   ao mesmo tempo. Teste pronto e não concluído: `gptokeyb2 ... -H back` contra o padrão. Provável correção: `-H back`
   (ou `HOTKEY=back` quando vazio) no lançador.
3. **Iluminação grosseira ao andar** (relato do Bruno): suspeitas, perfil `quality` do setup (pixel lights 7 -> 1,
   shadowResolution 2 -> 1) ou shaders convertidos para GLES. Não investigado.
4. Desempenho: limite de CPU na UnityMain. Próximo passo seria o profiler (`UA_PROF`) para ver se `RoundAndSortComponent`
   (33 mil), grama ou chunks dominam o quadro; depois, patches asmpatch.

## Estado dos aparelhos

- RG52 (`ark@192.168.0.209`, chave nova `SHA256:oeHUthMPfFen0dYdr0ZrclYRrJA3lEtBenJ4ssshA8U`): port instalado em
  `/roms/ports/graveyardkeeper`, port.env padrão; logs `log-base.txt` e `log-ab.txt`; prefs em 1280x720.
- RG43V (`ark@192.168.1.4` na rede 1.x): port instalado; **port.env ainda com censo + GC** (backup `port.env.orig`) e prefs
  1024x768 (backup `.orig`). Limpar ao retomar.
- WSL: Docker, zig, g++-aarch64-linux-gnu, Rust 1.88, .NET 8, ilspycmd instalados (só no usuário, exceto os pacotes apt).
