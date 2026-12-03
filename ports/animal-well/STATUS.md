# Estado do projeto

## Port PortMaster de terceiros (lido em 01/12/2026, noite)

"bread" publicou um port PortMaster (`github.com/bbbreaddd/animalwell-port`, zip em `Downloads/animalwell.zip`): **recompilação
estática do .exe Steam 1.0.0.20** (SHA-256 `783ce715…4346`, build 16245418) feita no próprio aparelho na 1ª execução
(kit com tradutor Capstone→C + clang-17), runtime SDL2 + **GLES 3.1**, shaders DXBC→GLSL ES e modo handheld com luz/bloom/água
simplificados. Não usa D3D12, Wine, box64 nem Vulkan. Análise completa: `port-knowledge/entries/recomp-estatica-pc-x86-64.md`.
Consequência: para jogar, o caminho é esse port (precisa do .exe Steam dessa build exata). Não testado por nós no RG43H/R36S.
**01/12/2026 noite: falhou no RG43H na etapa 1 ("Unsupported Animal Well.exe SHA-256").** O .exe do repack em Downloads é
**1.0.0.19** (sha256 `48c8044d…7bb1`), o port exige 1.0.0.20 (`783ce715…4346`). Não é defeito do port: o kit (ranges/metadata)
foi gerado para os endereços dessa build; pular a checagem daria código errado. Falta o .exe 1.0.0.20 da Steam do doster00.

**03/12/2026: Select+Start não fechava o port do bread no RG43H.** Causa: mapa SDL do `rk3562-joystick` com `guide:b8` e `back:b8`
(Select duplicado → gptokeyb2 não reconhece o combo; `port-knowledge/entries/select-start-saida.md`, caso 1). Correção no
`/roms/ports/Animal Well.sh` do console (original em `Animal Well.sh.orig`): logo após `get_controls`, tira o `guide:<botão do back>`
de `/tmp/gamecontrollerdb.txt` (só nas Custom Entries) e de `sdl_controllerconfig`. Lógica validada numa cópia do mapa; **falta o doster00 testar no aparelho.**

**03/12/2026 (2): vigia `exitwatch.py` instalado** (a retirada do `guide` não bastou: com o jogo aberto não havia nenhum
`gptokeyb2` rodando; por que ele não fica de pé não foi investigado). Arquivos: `port/bread/` aqui;
`/roms/ports/animalwell/exitwatch.py` no console; lançador anterior em `/roms/ports/animalwell/Animal Well.sh.antes-exitwatch`.
Medido: vigia ligado na partida aberta leu Select+Start no event4 e o jogo saiu limpo ("Native game frame run returned").
**Falta confirmar uma partida iniciada pelo menu** (vigia chamado pelo próprio lançador) e a volta ao ES.

## Rota ativa — Nintendo Switch (estado em 01/12/2026, fim da tarde)

**Como retomar:** [docs/SWITCH-RETOMADA.md](docs/SWITCH-RETOMADA.md) (reconstrução passo a passo, onde está cada coisa, próximos passos, plano de distribuição).
Diário técnico com evidências: [experiments/2026-12-01-droidplay-linux.md](experiments/2026-12-01-droidplay-linux.md).

- Jogo: edição Switch **1.0.10** (`010020D01AD24000`, atualização `v655360`), build-ids `main=6a6ec42f…`, `sdk=112ea664…`, sem RomFS, 46 shaders.
- Runtime: **DroidPlay Core** `f9c4792` (MIT; o motor do nxnative com host Android/Vulkan) portado para Linux pela camada `src/dmlinux`.
- Console: RG43H Pro ($CONSOLE_IP), dArkOS 1.13. **Instalado em `/roms/ports` ("Animal Well" no menu Ports)**, saves em
  `/home/ark/.local/share/animalwell-switch`.

| Parte | Estado | Evidência |
|---|---|---|
| Extração (prod.keys do Switch do doster00) | ok, build-ids iguais ao perfil | `experiments/2026-12-01-exefs-v655360.txt` |
| Lógica do jogo (backend null) | 60 fps, RSS 602 MB, 90 s estável | experimento, seção "Animal Well 1.0.10 real" |
| Imagem (Vulkan + VK_KHR_display) | **confirmada pelo doster00 (01/12)**; ~20 fps medidos, ~15 percebidos; RSS ~760 MB | `captures/switch/shot-game-25/35.png`, `aw-launch.png` |
| Som (ALSA) | **confirmado pelo doster00**; tempo real (relógio 0,999), 0 underruns | experimento, seção "Som e lançador" |
| Controle (evdev) | A/B e X/Y vinham trocados (doster00); corrigido no dmhost be18e81f (305=A, 304=B, 307=X, 308=Y), **falta reconfirmar** | — |
| Lançador (para/religa o ES) | **ok pelo menu**; Select+Start fecha e volta ao ES (doster00) | experimento |
| Confirmação do doster00 | imagem, som e saída ok; controle a reconfirmar | — |

Obrigatórios no Mali-G52: `DM_VK_POOL=0` (senão o compilador da libmali cai: `port-knowledge/entries/mali-nulldescriptor-texturesize.md`) e `DM_AUDIO=1`.

### R36S (01/12/2026, noite) — roda com imagem a ~6,7 q/s

- R36S $CONSOLE_IP (R36S-V12 Panel 4, DSI 640x480, dArkOS trixie, kernel 4.4.189). Port copiado no cartão (`/roms/ports/animalwell`, dmhost 31832867,
  que é o do RG43H e **não** roda aqui); testes em `~/aw-switch` (`scripts/r36s-null.sh`, `scripts/r36s-vk.sh`).
- Bloqueios achados e resolvidos (dmhost **99443d3d**, `build/dmhost-vk-r36s`):
  1. heap 2,62 GB → `mprotect` ENOMEM com overcommit 0 → reservas do guest com `MAP_NORESERVE` (apply-patches 5).
  2. libmali G31 r13 = **Vulkan 1.0.108, sem nenhuma extensão de WSI** (nem surface nem display) → instância/dispositivo 1.0 com extensões
     (apply-patches 6) + SPIR-V 1.3→1.0 em `vkCreateShaderModule` (`src/dmlinux/spv10.c`; `tools/spv10.py` validou 47/47 com spirv-val e o vkpipe
     criou os 45 pipelines no G31) + **front DRM**: blit para imagem 640x480, cópia para buffer do host, dumb buffer + page flip (`front_linux.c`,
     `DM_FRONT_DRM=1` força no RG43H; `DM_FRONT_SHOT=<pasta>` + `shot_now` captura).
- Medido: sem GPU 60 q/s de lógica (CPU sobra); com imagem **6,7 q/s** (quadro p50 145 ms), RSS 705 MB, swap 78 MB, 77 °C, 90 s sem queda.
  Capturas `captures/r36s/shot-1/2.png` (imagem certa). Som ligado, não ouvido; controle não testado. **doster00 ainda não viu a tela.**
- Pelo menu (dmhost 99443d3d instalado, antigo em `dmhost.before-r36s`): **doster00 viu a imagem** — "meio estranha" (redução 2x nearest do
  passe CRT 1280x720) e extremamente lento.
- G31 sem timestamps (`timestampValidBits=0`): perfil por passe impossível; medir por A/B (`scripts/r36s-ab.sh`, `GPU_MAX=`).
- GPU limitada pelo dArkOS a 400 MHz (disponível 600): quadro p50 **150 → 123 ms** (6,7 → 8,1 q/s), temperatura máx. 83 → 82 °C. Restaurado 400.
- **malisx2 0.6.1** (bmdhacks, MIT; driver Vulkan sobre kbase, sem libmali) roda no G31: Vulkan 1.1.368, `VK_KHR_display`, timestamps, BC.
  Pacote em `~/malisx2pkg` (só por `VK_ICD_FILENAMES=~/malisx2pkg/icd.json`, nada no sistema). Animal Well com ele pelo caminho VK_KHR_display:
  GPU 125 ms, quadro p50 166 ms (não mais rápido que a libmali). **Perfil de um quadro** (`experiments/2026-12-01-r36s-malisx2-prof.txt`):
  passe final 1280x720 = **38 ms (30%)**; dois passes 320x180 de 16–18 ms; o resto 1,4–8 ms. Próximo, se retomar: passe final direto em
  640x360 (ou 320x180 + escala no front), depois os dois passes de 16–18 ms.
- **Outro agente (OpenAI/Codex, sessão do doster00, ~16h no PC, 01/12):** experimento opt-in **`DM_AW_FINAL_DIV=2|4`** — o passe final
  (fs `85ad86ea910354b5`, CRT 1280x720) desenha no viewport reduzido e o front apresenta só a região escrita. Feito por
  `scripts/prepare-final-scale.py` (acrescentou o patch 7 em `apply-patches.py` sobre `gfx_vk_draw.inc` e um trecho no `front_linux.c`;
  backups `*.before-final-scale`). Binário no R36S: `~/aw-switch/dmhost-final-scale` **212ced05** (não guardado no PC; reconstruir com
  `build-vk.sh`). Runner próprio `scripts/r36s-perf-run.sh <rótulo> <s>` (resultados em `~/aw-switch/results/<rótulo>`, aperta A por
  `DM_KEYS` para entrar no jogo, captura a cada 30 s, perfil 30 s antes do fim, religa ES com 30%). Inspeção dos shaders:
  `scripts/wsl/inspect-aw-{final,heavy}.sh` → `build/*.spvasm`. Logs: `experiments/2026-12-01-r36s-{30fps-baseline,final2}.log`.
  Resultado dele (abertura, malisx2): passe final **38,1 → 9,8 ms**, GPU 126 → 97,5 ms, abertura ~9 q/s. Parou perguntando ao doster00 se
  pode reduzir efeitos (CRT, brilho, distorção) para buscar 30 q/s — **sem resposta**.
- **Claude, depois (malisx2 + `DM_AW_FINAL_DIV=2`, rodadas de 120 s com o runner dele, jogo já na 1ª sala):**
  - Perfil em jogo (GPU ~119 ms/quadro, quadro p50 108–111 ms ≈ 9 q/s): tiles `d301acea51fc3eb6` **21,8 ms** · brilho/blur
    `0beb3e2482cee6fa` (25 amostras, 128 desvios) **16,0 ms** · final `85ad…` 9,9 ms · luz `4ff61e31c7956800` (34 amostras, 1,4 KB de
    constantes, usa FragCoord) 8,3 ms · tiles 2ª camada `d301…` 5,5 ms · `287ac93d8df58825` 4,3 ms. São quads de tela cheia em 320x180.
  - FP16 (`aw-spvR`, `--relax-float-ops`): tempos por passe **idênticos** → descartado também no malisx2.
  - `spirv-opt -O` (`aw-spvO`): tempos por passe **idênticos** à base — **inconclusivo**: confirmar que `DM_SPV_DIR=~/aw-switch/spvO` foi
    de fato usado (o log não diz de onde cada módulo veio) antes de descartar.
  - Conta para 30 q/s (33 ms): mesmo tirando brilho e luz (~24 ms) sobram ~95 ms; o custo está nos shaders traduzidos do Maxwell em
    tela cheia (~150 ciclos/pixel no G31 a 400 MHz). Realista sem reescrever shaders: 10–12 q/s (+GPU 600 MHz ≈ +18%).
- **PAUSADO no R36S a pedido do doster00 (01/12 noite).** Estado do console: cartão com dmhost 99443d3d (libmali + DRM, abre pelo menu,
  ~7 q/s); `~/aw-switch` com dmhost-vk 99443d3d, dmhost-final-scale 212ced05, `spv`/`spvR`/`spvO`, `results/`; malisx2 em
  `~/malisx2pkg` (nada instalado no sistema); GPU em 400 MHz; ES de pé; nada rodando.
- Se retomar: 1) confirmar o teste `spirv-opt`; 2) decidir com o doster00 os cortes de efeito (opções no `port.env`, desligadas por padrão,
  com captura antes/depois); 3) shader `d301` (tiles) — ver se dá para trocar o quad de tela cheia por desenho só das células visíveis;
  4) levar `DM_AW_FINAL_DIV` e o malisx2 para o lançador do menu.
- Sem `DM_NORESERVE` o build `build-dmhost.sh` (null) não compila mais o hle_svc.c corrigido; usar `build-vk.sh`.

Próximos passos (ordem combinada com o doster00 em 01/12): 1) doster00 reconfirmar ABXY; 2) **desempenho** (20 → 60 fps); 3) depois, distribuição
(setup no console a partir de `prod.keys` + NSPs; plano em `docs/SWITCH-RETOMADA.md`).

Regras deste port: o NSP veio de torrent e é só estudo no aparelho do doster00; **nada do jogo nem derivado** (ExeFS, `patched/`, `spv/`,
`build/aw-port-com-dados.tgz`) é distribuído. Chaves baixadas (`ProdKeys.NET`, zip e o `prod.keys` em Downloads) foram recusadas; só o `prod.keys`
da área de trabalho, declarado pelo doster00 como do Switch dele, foi usado.

## Histórico — edição PC

- Atualizado em: 01/12/2026 (manhã, ~07:30 no relógio do aparelho). doster00 liberou o console para testes sem perguntar.
- Objetivo e critério de conclusão: Animal Well (PC, x86-64, só D3D12) jogável no RG43H por box64 + Wine x86-64 + vkd3d
  upstream. Etapa atual: primeira imagem na tela.
- Projeto / branch / commit: sem repositório. Jogo do doster00 em `C:\Users\usuario\Downloads\Animal Well` (repack,
  steam_api64 trocado; estudo apenas, nunca distribuir).
- Aparelho: RG43H Pro 2 GB, dArkOS 1.13 (trixie, glibc 2.41), kernel com **39 bits** de VA, **$CONSOLE_IP** (01/12 manhã; antes $CONSOLE_IP). O SSH cai com
  frequência (arquivo grande: pelo cartão; teste longo: script no aparelho com `setsid`, log em arquivo).

## Montagem no RG43H (tudo em `/home/ark/aw`, ~2 GB; `rm -rf /home/ark/aw` reverte, nada no sistema)

| peça | origem | observação |
|---|---|---|
| `box64` v0.4.4 (`2f130fa`) | compilado cruzado no WSL `~/aw/box64/build` (sysroot trixie `/tmp/ts-sysroot/root`, `ARM_DYNAREC=ON`) | sem símbolos no aparelho, sha256 `56d53f88063e…` |
| `x64lib/` | `box64/x64lib` (libgcc_s, libstdc++, libunwind x86-64) | `BOX64_LD_LIBRARY_PATH` (sem `make install`) |
| `wine9/` | Kron4ek **9.0 amd64** (`cf0c09d4346d…`) | o que funciona; prefixo `pfx-wine9` |
| `wine/` | Kron4ek 11.22 amd64-wow64 (`e2967393…`) | **aborta** (39 bits de VA); pode apagar |
| `xvfb/` | Xvfb + xkbcomp + 5 libs do Debian trixie | "/usr/bin" trocado por "/tmp/xkb" no binário (caminho do xkbcomp); o script copia o xkbcomp para /tmp/xkb |
| `vkbridge/libvulkan.so.1` | `src/vkbridge` (vkbridge.c do NSMBW + `mkexports.py`) | sha256 `0a028b96fb19…` (modo `shared` + contadores de present); anteriores no aparelho: `.antes-first` (`baac8c3b`), `.first`, `.shared` (`99bace00`) |
| `game/` | exe, steam_api64.dll, steam_appid.txt | dados do jogo: não distribuir |

Scripts (em `scripts/`, cópia no aparelho): `wine-box64-teste1.sh` (driver null), `wine-box64-teste2.sh` (Xvfb + winex11
+ ponte; `WINEDEBUG_JOGO`, `BOX64_DYNAREC` etc. por ambiente), `teste3-imagem.sh` (para o ES, roda o teste 2 com
`BOX64_DYNAREC=0`, captura kmsgrab em 60/100/140 s, religa o ES e zera o volume).

## Resultados (30/11–01/12)

1. Análise do exe (`src/analise/`): 46 shaders DXBC SM5.0, 1 root signature, só tex2d, **sem bindless**.
2. vkd3d 1.2 nativo (`experiments/2026-11-30-vkd3d-nativo/`): dispositivo, root signature e 45/45 PSOs OK sem descriptor indexing.
3. Wine 11.22 aborta (`virtual.c set_mem_area_state` assert, 39 bits). **Wine 9.0 sob box64 funciona** (prefixo 54 s, `cmd /c ver`).
4. Driver null: DXGI precisa de GL ou de Vulkan com driver de janela → precisa de X (Xvfb) + winex11.
5. winex11 pede `VK_KHR_xlib_surface` (o Mali só tem `VK_KHR_display`/headless) → ponte `src/vkbridge`:
   - anuncia xlib surface e cria plane surface por `VK_KHR_display`;
   - repasses de 245 funções exportadas (o winex11 faz `dlsym` direto);
   - finge `VK_EXT_vertex_attribute_divisor` (exigido pelo adaptador Vulkan do wined3d) e o retira no `vkCreateDevice`.
6. **Com `BOX64_DYNAREC=0`: fábrica DXGI, adaptador Mali-G52, `D3D12CreateDevice` e `vkCreateDevice` OK; o jogo chega a
   `CreateSwapChainForHwnd`**. ~200% CPU (interpretado), ~1,5 GB livres. Com dynarec cai em ~5 s **dentro do
   steam_api64.dll do repack** (reescreve página de código já executada; o box64 não trata).
7. Teste de imagem com o ES parado (01/12 00:08): **tela preta**. Causa achada (`experiments/2026-12-01-vkdisplay/`):
   na libmali do RK3562 a **1ª instância com `VK_KHR_display` fica com a tela** e as criadas enquanto ela vive veem 0
   displays. A ponte punha a extensão em todas; a do wined3d nascia antes. Nativo com ES parado: 1 display 1024x768, 1 plano.
8. Ponte corrigida (`VKBRIDGE_DISPLAY=xlib` padrão: só instâncias que pedem xlib surface; `VKBRIDGE_SKIP_ENGINES`,
   palpite `Damavand,wined3d`; log de app/motor/instância). **Teste de imagem 2 disparado às 00:15 (120 s); resultado NÃO
   lido**: o SSH caiu. Log em `/home/ark/aw/teste2.log` e `teste3.log`, capturas em `/home/ark/aw/shot*.rgb`.

9. **Teste de imagem 2 lido (01/12 manhã)**: o jogo cria **dois** dispositivos D3D12 em duas threads (janelas 0x10066 e
   0x2005A); as duas instâncias vkd3d viam 0 displays → `vkCreateWin32SurfaceKHR` -3 → recria tudo em loop.
10. Modo `first` (só uma instância viva com a extensão + sonda): a única instância com `VK_KHR_display` **nasce** vendo 0.
11. `experiments/2026-12-01-vkdisplay/vkdisp3.c` (nativo, ES parado): **só vê a tela a instância criada quando nenhuma outra
    instância está viva no processo**, com ou sem `VK_KHR_display`; destruída a outra, volta. Xvfb não interfere.
    No Wine a instância do wined3d ("Damavand") vive sempre → o vkd3d nunca vê a tela.
12. **Ponte modo `VKBRIDGE_DISPLAY=shared`** (padrão no `teste2.sh`): uma instância real só (1ª chamada, todas as extensões
    do driver, versão máxima), mesmo handle para todos com contagem de refs. Resultado: nasce vendo 1 display,
    2 superfícies e **2 swapchains 1024x768 criados**, o jogo roda sem cair (teste 4, 180 s).
13. Teste 5 (interpretado, 300 s, contadores): swapchains em ~20 s, ~200 s sem log (carregando), shaders a partir de
    ~220 s (64 até 290 s); **0 acquire / 0 present**, capturas pretas. Está lento, não travado.
14. Dynarec + `BOX64_NODYNAREC` só na faixa do steam_api64 (0x13F910000-0x13FC34000): cai em 5 s, escrita em 0x3BD90010
    a partir da DLL. É o Detours do repack: região RWX → R-X (trampolins executados/compilados) → RWX → escrita falha e o
    box64 não trata (nenhuma mensagem "Strange SIGSEGV"/SMC; repassa ao Wine). Causa no box64 não achada.
15. Dynarec + `BOX64_NODYNAREC=0x3BD90000-0x13FC34000` (trampolins + DLL + todo o lado PE do Wine sem dynarec; o exe em
    0x140000000 compilado): passa da falha, **102 shaders entre 20 e 50 s** (vs 64 em 300 s), memória livre 940→530 MB,
    e morre aos ~60–70 s em `assert(!status && "vkCreateGraphicsPipelines")` do winevulkan (thread 01c0). Não é OOM
    (o OOM killer está desligado neste dArkOS). As AV em 0x13FFB1860 (kernel32) antes disso são sondagens tratadas.
16. Teste 8 (interpretado, 900 s, para ver se o mesmo assert aparece sem dynarec) **interrompido** a pedido do doster00; refazer.

## Próximos passos

1. Refazer o teste 8 (`BOX64_DYNAREC=0 CAPS="400 600 850" teste3-imagem.sh 900`). Se o assert de pipeline também aparecer
   interpretado → problema real de pipeline/libmali (achar o PSO: `VKD3D_DEBUG=trace` filtrado, ou logar
   `vkCreateGraphicsPipelines` na ponte com resultado). Se não → dynarec/memória.
2. Logar `vkCreateGraphicsPipelines` na ponte (resultado, nº de estágios) para separar "VkResult de erro" de "falha na chamada".
3. Detours + dynarec: entender por que o box64 não trata a escrita na página que voltou a RWX (ler `my_mprotect` /
   `updateProtection` com `BOX64_DYNAREC_LOG=1` só nessa região) — com isso a faixa NODYNAREC volta a ser só a DLL.
4. Memória: com dynarec sobra ~530 MB; medir o RSS do jogo e do wineserver.
5. Depois da 1ª imagem: CPU, controles, áudio (XAudio2 → FAudio do Wine), tela cheia 1024x768.

- Validação: local (análise) / aparelho (vkd3d nativo, Wine 9 roda, D3D12 cria dispositivo, superfície e swapchain na tela) — **sem quadro apresentado, sem imagem**, áudio, controle.
- Limitações: formato das texturas (BC=false no Mali) não conferido; velocidade com dynarec desconhecida.
