# DroidPlay Core → host Linux ARM64 (sondagem, 01/12/2026)

- Código: [DroidPlay Core](https://github.com/enjoyerofslop/droidplay-core) `f9c4792d9a86ba67381562739c069f40d037943f` (MIT), clone parcial no WSL em
  `~/sw/droidplay-core` (sparse: `dm/android`, `dm/host`, `dm/gfx`, `dm/tools`, 4 libs de `dm/third_party`, perfil `dm/games/010020D01AD24000`, docs).
  Scripts: `scripts/wsl/clone-droidplay.sh`, `droidplay-sparse*.sh`, `probe-compile.sh`, `probe-link.sh`.
- Toolchain: clang 21.1.8 do WSL + sysroot trixie `/tmp/ts-sysroot/root` (glibc 2.41 = RG43H), `-march=armv8-a` (o upstream usa `armv8.2-a+lse`;
  o A53 não tem LSE; o assembly do host não usa instruções LSE; o reescritor só as cita para *recusar* spin loops com elas).

## Perfil do Animal Well no upstream (`dm/games/010020D01AD24000/game.tsv`)

`build v655360 1.0.10 main=6a6ec42ffb98642a11f17a0d5e23c702 sdk=112ea664a8df622911758ef8abc94802` (build-ids a conferir com `swpkg.py exefs`).
Memória: `mem_reserve 0xe0000000`, `app_pool 0xCD500000` (heap de 2816 MB declarada; bss do main 536 MB), `sys_resource 0`. Sem RomFS. `pad_layout simple`.

## Resultado da sondagem de compilação (sem ligar)

| Passo | Resultado |
|---|---|
| 64 fontes do `dmhost` (host + NVN + gfx `null` + front CLI + demo NVN), sem `__ANDROID__` | 0/64: `#error "só Android"` do `dm_android.h` e `getdtablesize` duplicado |
| idem com `src/dmlinux/gen-compat.sh` (cópia ajustada de `compat/`) | **63/64**; falta `plat_android.c` porque `dm.h` só usa o caminho x18 com `__ANDROID__` |
| bionic usado de fato | `android/api-level.h` (substituto em `src/dmlinux/compat`), ADPF/AThermal (só em `plat_android.c`), AAudio (`coreaudio_aaudio.c`), MediaCodec (`media_android.c`), AHardwareBuffer (só no modo opcional `DM_VK_RAW_GMEM`) |
| Ligar o executável com `-D__ANDROID__` | **não executado**: comando bloqueado pelo classificador de permissões do Claude Code em 01/12 |

## Riscos identificados (hipóteses, a medir)

1. **x18**: o código do jogo reescrito acha seus slots por x18. O Android preserva x18 (sistema compilado com shadow call stack); na glibc/libmali o
   x18 é temporário comum. `dm/host/entry.S` salva o x18 na entrada do gate e **não o restaura** na volta ("leave it alone"). No Linux a volta precisa
   recarregar o x18 do bloco da thread (`plat_android.c t_blk`). Teste discriminante: `tests/selftest_nso.py` (NSO sintético, sem dados do jogo) no RG43H.
2. Vulkan: descriptor indexing e memória crua (`DM_VK_RAW_GMEM`) são **opcionais** no `gfx_vk.c`; extensões obrigatórias ainda por auditar contra o
   libmali g29p1 (`VK_KHR_display` no lugar de `VK_KHR_android_surface`; quantos descriptor sets o G52 aceita: o host usa um por estágio + pool).
3. Shaders: tradução no PC (`dmsh_xlate`, Ryujinx.Graphics.Shader, .NET) — dotnet não está instalado no WSL.
4. Áudio: trocar `coreaudio_aaudio.c` por ALSA/SDL. Vídeos: avaliar se o Animal Well usa `hle_movie` (se não, stub).

## Ligação e autoteste no RG43H (01/12/2026, tarde; ligação liberada pelo doster00)

- `scripts/wsl/probe-link.sh` (compila tudo com `-D__ANDROID__`, 0 falhas, libvpx e assembly incluídos) + `probe-relink.sh` (runtime do gcc 14 via
  `--gcc-install-dir`, + `src/dmlinux/linux_stubs.c`: AudioToolbox sem saída, vídeos H.264/AV1 recusados, `vk_result_str`). Faltavam só 31 símbolos,
  todos dessas três partes. `dmhost` aarch64 glibc, 2,1 MB, sha256 `412e6fce1511…`.
- `scripts/wsl/selftest-build.sh`: NSO sintético do upstream (`selftest_nso.py`, clang 21 + llvm-objcopy-21) → `patch_nso.py` com `DM_TARGET=android`
  (venv `~/sw/venv-dm` com lz4/capstone) → `build/dmhost-selftest.tgz` → RG43H `/home/ark/dmtest` (`rm -rf ~/dmtest` reverte).
- `DM_DBG=1 ./dmhost patched main`: **`selftest: PASS (x18 slot, TLS, TLR, gate, import, guest thread)`**, rc 0. Espaço do guest reservado em
  0x6ea2000000 (+0x10ed600000 virtual) — cabe nos 39 bits. Único [RED]: sem string de versão do SDK (esperado no NSO sintético).
- `DM_NVN_DEMO=3`: janela NVN 1280x720 com 2 texturas, 3 quadros limpos e apresentados pelo backend `null` (pixels 0, esperado sem GPU).
- O risco do x18 (item 1 acima) **não apareceu** neste teste; ele chama pouca coisa da glibc dentro dos gates. Continua a vigiar com o jogo real.

## Próximo teste

Backend `gfx_vk.c` no lugar do `null`: superfície `VK_KHR_display` em vez de `VK_KHR_android_surface` (front Linux novo, ver
`port-knowledge/entries/vulkan-display-uma-instancia.md`), ES parado; meta = demo NVN com o triângulo (`synth_shaders.py` + `dmsh_xlate`, que pede .NET no WSL).
Depois: áudio ALSA no lugar do AudioUnit nulo. Nada disso precisa dos dados do jogo.

## Animal Well 1.0.10 real no RG43H, backend null (01/12/2026, tarde)

- Chaves: `prod.keys` da área de trabalho, **declarado pelo doster00 como extraído do Switch dele**; perfil de dump do Lockpick (tem `device_key_4x`,
  `sd_seed`, `eticket_rsa_keypair`). Copiado para `~/sw/keys` (600) no WSL; nunca impresso. O `ProdKeys.NET` baixado **não** foi usado.
- `scripts/wsl/dotnet-nxextract.sh` (.NET 10.0.404 em `~/.dotnet`) + `extract-aw.sh`: "the keys open all 2 packages", 1.0.10, ExeFS em
  `gamedata/switch/v655360/` (rtld, main, sdk, main.npdm; sem RomFS). `swpkg.py exefs` → `experiments/2026-12-01-exefs-v655360.txt`:
  **build-ids iguais ao perfil** (`main 6a6ec42f…`, `sdk 112ea664…`), hashes ok, bss do main 536,6 MiB, 49 serviços no NPDM.
- `scripts/wsl/patch-aw.sh`: main 723 slot refs / 2 gates; sdk 109 gates, 2 cuts do perfil. Pacote `build/aw-switch-pkg.tgz` → RG43H `~/aw-switch`.
- Teste 1 (`dmhost` 412e6fce): SDK inicia, `nnMain`, hid, audren, save, janela NVN, shaders; **SIGSEGV em `_Unwind_ForcedUnwind` ← `pthread_exit`**
  quando uma thread do guest sai (a glibc desenrola por DWARF; o bionic não).
- Correção: `src/dmlinux/apply-patches.py` (macro `DM_GLIBC_EXIT`): `setjmp` no `thread_main`, `longjmp` no `thread_exit`, a função da thread retorna.
  `scripts/wsl/build-dmhost.sh` → `dmhost` 36fb07a0.
- Teste 2 (`scripts/aw-switch-null.sh 90`, ES ligado, sem janela): **90 s sem queda, 4500 quadros, frame time p50 16,67 ms / máx. 19 ms (60 fps),
  RSS 602 MB estável** (VSZ 72 GB de reserva), audren em tempo real (0,9 ms/quadro, taxa 1,000; saída muda), SIGTERM → saída limpa.
  Sem GPU: o custo do replay Vulkan ainda não está nesse número.

## Próximo teste (atualizado)

1. Front Linux com `gfx_vk.c`: superfície VK_KHR_display (uma instância só), ES parado; primeiro a demo NVN, depois o jogo. Shaders: `dmsh_xlate`
   (.NET já instalado) + `spv_android.py` sobre os 46 BNSH do main.
2. Áudio ALSA no lugar do AudioUnit nulo; controle por evdev/SDL (`hle_hid.c`).

## Imagem no RG43H (01/12/2026, tarde)

- `src/dmlinux/front_linux.c`: superfície VK_KHR_display na única instância (a do replay, `gfx_vk.c`), blit do último quadro com proporção mantida
  (nearest; `DM_FRONT_FILTER=linear`), evdev do `rk3562-joystick` (A=304, B=305, X=308, Y=307 pela posição; Select+Start sai). `apply-patches.py`
  2) instância com `VK_KHR_display` (`DM_LINUX_DISPLAY`), 3) `DM_SPV_DUMP=<pasta>` grava os módulos como o driver os recebe. `compat/android/hardware_buffer.h`
  (AHB falha: rota opcional). `scripts/wsl/build-vk.sh` → `dmhost` c9dc87ec (cópia `build/dmhost-vk`).
- Demo NVN no painel: 1024x768 a 60 Hz, 599 quadros em 10 s; leituras de pixel da demo iguais às esperadas.
- Shaders: `scripts/wsl/shaders-aw.sh` (shader_split + spv_build com o dmsh_xlate do repositório, .NET 10): 46/46 traduzidos (`build/aw-spv.tgz`, derivado do jogo).
- **Queda no compilador da libmali g29p1** (SIGSEGV addr 0x44, `libmali.so+0x1c5457c`, thread "NVN queue repla") ao criar pipeline com os 5
  fragment shaders que têm `textureSize` (`OpImage` + `OpImageQuerySizeLod`). Descartados: filtro bilinear no shader (`DM_VK_BILINEAR=0`),
  inline da função auxiliar (`spv-inline.sh`). Sem a consulta (variante `nosize`) a queda passa ao próximo shader. O par despejado compila fora do jogo
  (`src/dmlinux/tools/vkpipe.c`). **Causa: `nullDescriptor` do VK_EXT_robustness2**, ligado pelo host junto com o pool de texturas: `DM_VK_POOL=0` → sem queda.
- Jogo com `DM_VK_POOL=0` (padrão em `scripts/aw-switch-vk.sh`): sem queda em 40 s, ~20,7 quadros/s depois do carregamento (206 em 10 s), RSS ~760 MB.
  Capturas `captures/switch/shot-game-25.png` (logo BIGMODE com o glitch da abertura) e `-35.png` (cena de abertura com scanlines), 16:9 em 1024x576.
  **Imagem a confirmar pelo doster00**; som ainda mudo; controle não testado com o jogo.

## Próximo

1. doster00 confirmar imagem e controle no aparelho. 2. Desempenho: 20 fps contra 60 da lógica com backend null → medir CPU por thread (replay NVN vs. jogo),
   GPU a 1 GHz (`perfoc`), `DM_VK_*` de submissão. 3. Áudio ALSA. 4. Launcher para o ES (`/roms/ports`).

## Som e lançador (01/12/2026, tarde)

- `src/dmlinux/coreaudio_alsa.c` (no lugar de `coreaudio_aaudio.c`; `-DDM_AUDIO_ALSA`; libasound por dlopen): thread que chama o render do host e grava com
  `snd_pcm_writei` bloqueante em `default` (dArkOS: plug → softvol → dmix 44,1 kHz). Precisa de `DM_AUDIO=1` (sem ele o host usa o silent sink).
- **Armadilha:** o host consome a fila só em quanta inteiros de 5 ms (240 quadros a 48 kHz). Renderizando o período do ALSA (1114) numa chamada, ou em
  blocos com sobra de 154, a sobra voltava em zeros sem consumir: relógio do áudio 0,861 = 960/1114 (o ALSA estava certo: 47.977 quadros/s, 0 underruns).
  Render e escrita em quanta de 240 → relógio 0,999. Latência maior (`DM_ALSA_LATENCY_MS=100`) não mudava nada (descartado).
- Lançador: `port/Animal Well.sh` (systemd-run como ark, fora do cgroup do ES) + `port/animalwell/run.sh` (para o ES, `DM_AUDIO=1`, `DM_VK_POOL=0`, saves e
  cache em `/home/ark/.local/share/animalwell-switch`, `port.env` opcional, religa o ES no fim). `scripts/wsl/port-pack.sh` monta `build/aw-port-com-dados.tgz`
  (**com dados do jogo: só para o aparelho do doster00**). No RG43H em `/roms/ports` (dmhost e6f95d79).
- Teste do lançador por SSH: ES parado sozinho, painel + ALSA + controle, 624 quadros em 43 s, `systemctl stop animalwell-1000` → saída limpa e ES de volta.
  O processo aparece como "0x1001 main thr" (o host renomeia a thread principal): `pkill -x dmhost` não o acha; usar a unidade do systemd.
  Captura `captures/switch/aw-launch.png` (cena dos coelhos na abertura).
- Falta: doster00 testar pelo menu (imagem, som de verdade, controle, Select+Start), desempenho (~20 fps).

## Teste do doster00 pelo menu (01/12/2026, fim da tarde)

- Imagem e som ok; Select+Start fecha e volta ao ES; parece ~15 fps. A e B trocados (X/Y provavelmente também): o mapeamento supunha 304 = direita.
  Corrigido em `front_linux.c` (305 `BTN_EAST` = A, 304 `BTN_SOUTH` = B, 307 `BTN_NORTH` = X, 308 `BTN_WEST` = Y); dmhost be18e81f instalado em
  `/roms/ports/animalwell` (anterior em `dmhost.before-abxy`). Falta reconfirmar.

## Desempenho: diagnóstico (01/12/2026, noite)

Ferramentas: `scripts/perf-sample.sh` (CPU por thread, carga da GPU), `scripts/perf-ab.sh "<rótulo>" VAR=valor` (rodada de 50 s + resumo),
perfil de um quadro com `touch ~/aw-switch/prof_now` (precisa de `DM_DUMP_DIR`, já no `aw-switch-vk.sh`). Console já em `performance`
(CPU 2016 MHz, GPU 900 MHz, memória 798 MHz).

- Medição base: quadro p50 ~60 ms (13–17 fps), **GPU 47–48 ms/quadro**, NVN submit+present 7,5 ms; CPU total 52% (jogo 12%, `mali-cmar-backe` 20%, áudio 14%).
- Perfil de um quadro: o jogo desenha a 320x180 em ~60 passes (quad de tela cheia quase todos) + o passe final a 1280x720 (6,4 ms); passes triviais de
  320x180 custam 0,5–0,8 ms cada; o mais caro (tiles, `d301…`) 6,6 ms.

| Teste (uma variável) | GPU ms/quadro | Quadro p50 | Conclusão |
|---|---|---|---|
| base | 48,6 | 60,4 | — |
| A `DM_VK_BILINEAR=0` | 49,0 | 60,8 | filtro emulado não pesa |
| B `DM_OPMODE=0` (portátil) | 46,7 | 58,7 | ≤ 4%, dentro do ruído |
| C todos os SPIR-V com `spirv-opt -O` (−65% instruções) | 48,9 | 60,9 | o compilador da libmali já otimiza |
| D `perfoc on` (GPU ~960 MHz) | 46,9 | 58,9 | GPU +7% → −3% |
| G memória a 528 MHz (−34%) | 48,6 (busy 50,5) | 57,9 | banda pesa pouco |

**Conclusão (hipótese a provar):** nem ALU, nem textura, nem banda explicam os 48 ms; sobra **custo fixo por passe** (~0,4–0,5 ms × ~60):
o replay usa `LOAD_OP_LOAD`/`STORE_OP_STORE` em todo passe, layout `GENERAL` (provavelmente sem AFBC) e barreiras completas entre passes
(`gfx_vk_draw.inc:1467`). Mais ~12 ms/quadro de GPU parada esperando a CPU (quadro 60 vs GPU 48).

Próximo teste discriminante: micro-benchmark no RG43H (extensão do `src/dmlinux/tools/vkpipe.c`) com 60 passes 320x180 e um shader de 10 amostras,
comparando o padrão do replay (LOAD/STORE + GENERAL + barreira total) com o ideal (DONT_CARE + layouts ótimos + dependências de subpasse).
Se o ideal for muito menor, mexer no replay: loadOp DONT_CARE quando o primeiro draw cobre o alvo sem blend, layouts ótimos, barreiras mínimas,
CPU/GPU em paralelo. Referência NextOS (`docs/NEXTOS-AVALIACAO.md`): GLES2 com alvos de 8 bits e fila assíncrona com fences — o driver GLES da Mali
já faz essas otimizações sozinho, o que provavelmente é o que permite o R36S (meta do doster00: rodar no R36S como os ports da NextOS).

## Micro-benchmark e barreira estreita (01/12/2026, noite)

- `src/dmlinux/tools/vkpasses.c` (+ `scripts/wsl/vkpasses-build.sh`): 60 passes 320x180 em pingue-pongue, 10 amostras. Por passe (fmt 37 / 91):
  ideal 599/605 µs; general ~0; mutable 0–10%; load +7–10%; **barreira completa +43%**; replay (tudo) 851/874. Sem amostras: ideal 95/191 µs, replay 214/339.
  Rodada 2: replay 631 → **replay-narrow 478 µs = ideal** (barreira só de saída/fragment → fragment).
- O replay sincroniza cada passe pelas dependências do render pass (`gfx_vk_draw.inc:1477`, ALL_COMMANDS nos dois sentidos). Patch 4 do
  `apply-patches.py` (`DM_LINUX_NARROW`, `DM_VK_NARROW_PASS=0` desliga): 3 dependências estreitas. Conferido: nenhum dos 46 shaders lê textura no vertex
  nem escreve em storage. dmhost 414eafc2 (só em `~/aw-switch/dmhost-vk`, **não instalado no menu**).
- Jogo (mesma sessão): original GPU 39,9 ms, quadro 47,4 ms, 15,6/s → estreito GPU 34,9 ms, quadro 42,4 ms, 17,2/s (−12% GPU).
- **Pendente:** o doster00 viu "cores zuadas" na abertura e depois durante os testes (variantes A bilinear off, C spirv-opt, H estreito); pelo menu
  (dmhost be18e81f, sem nada disso) está normal. Falta comparar a tela de título com e sem `DM_VK_NARROW_PASS` (`scripts/rgba-diff.py`).
- Comparação de cores: o doster00 viu a diferença na tela (variante 1). Por pixel, a tela de título não serve (anima por quadro; duas rodadas originais
  já diferem 15%); por número de quadro (`DM_VK_DUMP=1300`) também não: o jogo grava 63 passes num caso e 49 no outro no mesmo quadro.
  Variantes: 2 (só entrada estreita) 15,5 q/s; 3 (só saída estreita) 18,3 q/s, GPU 40,3 ms — **cores não conferidas**. Padrão do patch mudou para
  **0 (desligado)** até o doster00 conferir a variante 3 na tela. Scripts: `scripts/rgba-diff.py`, `scripts/dump-diff.py`.

## Mais testes de desempenho e o método da NextOS (01/12/2026, noite — sessão encerrada a pedido do doster00)

- **Como a NextOS faz (binário publicado do Terminator 2D, com nomes de função):** API NVN própria (`cotm_nvn*`, ~170 funções `nvn_*`) sobre GLES2;
  **shaders do Switch traduzidos de antemão para GLSL ES 1.00** e embutidos como texto (134 no binário, de Mega Man `ms_` e T2D `t2_`; nenhum do Animal
  Well, apesar do código `AW_*`): constant buffers viram uniforms `ms_<estágio>_c<cbuf>_<vec4>`, helpers `fma`, `ms_channel`/`ms_apply_swizzle`,
  `ms_demoted`, `main` embrulhado para clip control do NVN; **fragment em `precision mediump float`** (63 de 64), vertex em highp. Scripts:
  `scripts/wsl/t2-dwarf.sh`, `t2-shaders.sh`, `t2-glsl.sh` (saída em `~/sw/nextos-t2`).
- **Teste I — FP16 nos fragment** (`spirv-opt --relax-float-ops`, `~/sw/aw-spvR`, `scripts/wsl/spv-relax.sh`): GPU 41,1 → 41,5 ms. Sem efeito no Vulkan.
- **Teste J — modo de apresentação** (`DM_FRONT_PRESENT`, novo em `front_linux.c`): o driver só oferece FIFO. Medido: o present segura o `qmu` do replay
  só 0,13 ms por quadro (não é gargalo). A 1ª rodada J usou binário velho (build falhou com patch 4 duplicado) e foi descartada; `build-vk.sh` agora
  restaura do git os arquivos que o `apply-patches.py` toca antes de aplicar.
- **Teste K — soltar o quadro antes do fim do blit** (`DM_FRONT_EARLY_UNLOCK=1`): quadro preso 48,4 → 0,29 ms, mas 12,5 → 12,6 q/s. Também não é gargalo.
- Os números absolutos desta última hora (12–13 q/s, GPU ~48 ms) ficaram abaixo dos de antes (15–17 q/s) — console mais quente; comparar só dentro da mesma rodada.
- dmhost de teste atual: 31832867 (`~/aw-switch/dmhost-vk`); o menu continua com be18e81f (estável, sem barreira estreita).

### Onde paramos (próximos passos)

1. **Barreira estreita sem furo de cor.** É o único ganho comprovado (−12% GPU com a variante 1, 18,3 q/s com a variante 3), mas a variante 1 mudou as
   cores na tela (doster00). Comparar por captura não serviu (a abertura anima por quadro; o jogo nem grava o mesmo número de passes no mesmo quadro).
   Próximo: o doster00 olha a tela com `DM_VK_NARROW_PASS=3` e `=2`; ou achar o furo por raciocínio (suspeita: algo depois do passe que não é fragment nem
   transferência com `cb_barrier`, ex.: cópias de write-back `lin_writeback`/`lsc_copy` no `rp_end`, ou leituras do front).
2. Hipóteses já descartadas (não repetir): bilinear emulado, modo portátil, `spirv-opt -O`, FP16, GPU +7%, memória −34%, modo de apresentação, lock do quadro.
3. Hipóteses abertas: a NextOS usa GLES2 + shaders GLSL ES traduzidos offline — um backend GLES para o replay seria o caminho deles (e o do R36S);
   passe final 1280x720 (6,4 ms) em resolução menor; alvos de 16 bits → 8 bits (custo fixo de passe 191 → 95 µs no micro-benchmark).
4. Pendente do doster00: port **Bloodborne** da NextOS em Downloads (aparece na busca por `nxgl` no Discord deles) — ainda não analisado.
