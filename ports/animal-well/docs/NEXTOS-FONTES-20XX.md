# Fontes do adaptador NextOS do 20XX e do runtime Terminator 2D, comparadas com o nosso Animal Well

Estudo só de leitura, 02/12/2026. Nada rodou no console.

- Origem: `C:\Users\usuario\Downloads\20XX.zip`. Extraído em `D:\Projetos\ports\_tmp\20xx-nextos\` **sem** o NSP e sem `prod.keys`/`title.keys`
  (o zip traz os três em `20xx/gamedata/`: não reutilizar e não redistribuir). As fontes estão em `20xx/source/adapter-sources.zip`,
  descompactadas em `_tmp/20xx-nextos/src/` (564 arquivos). A análise de hoje cedo (`entries/switch-recomp-nativo-portlandia.md`) não tinha
  visto esse zip e por isso errou o mecanismo; a entrada foi corrigida.
- Licença: runtime e SDK em **GPL3** (`sdk/LICENSE`, `licenses/NATIVE-GPL3.txt`, `source/LICENSE`); `bcdec` (MIT/Unlicense) e trechos de
  áudio do Ryujinx (MIT) inclusos. Ideias podem ser reaproveitadas à vontade; **copiar código** para o `dmhost` torna o binário distribuído GPL3
  (o DroidPlay é MIT, então a combinação é possível, mas a licença do pacote muda).
- Compilador deles: Zig 0.13 (`zig cc -target aarch64-linux-gnu.2.27 -mcpu=cortex_a35+crypto`), stubs de `libEGL`/`libGLESv2` só para ligar.
- Binário `20xx-nx`: ELF AArch64 com debug_info, sha256 `2455356453ef…a814`.

## 1. As duas peças do pacote

| Peça | Pasta nas fontes | O que é |
|---|---|---|
| Runtime "PortCompat" (do Terminator 2D, commit `c0f07d94`) | `PortCompat/research/switch-terminator2d-20261024/source/native` | loader + host Horizon + **ponte NVN → GLES2**. É a mesma base dos ports Momodora (CotM), Mega Man e **Animal Well** da NextOS (código `AW_*` e `ANIMAL_WELL_SHADERS` dentro) |
| Adaptador 20XX | `20XX_ArkOS/` | `tools/build.py` copia o runtime acima, **aplica remendos de texto** no `loader.c`, `clocks.h`, `ipc.h`, `network.h`, `filesystem.h`, troca a `nvn_bridge.h` por uma vazia e acrescenta `xx_gles.h` (199 KB) |

## 2. O loader (comum a todos os ports da NextOS)

`loader.c`, `main()`:

1. Mapeia cada segmento NSO original (`rtld`, `main`, `subsdk0-2`, `.text/.rodata/.data`) no **endereço fixo** do Switch (`0x8000000…`, tabela
   gerada `image_table.h`); segmentos só-leitura podem vir por `mmap` do arquivo (`t2_image_file_map.h`). **Não é recompilação**: o código ARM64
   do jogo roda como está, e quem reloca é o próprio `rtld` do jogo ("ENTER original rtld; no manual relocations").
2. Varre todo segmento executável e troca por `brk #0x10d` (`0xd421a000`) cada `svc`, `mrs tpidrro_el0`/`tpidr_el0`, `msr tpidr_el0` e
   `mrs cntvct/cntfrq`; guarda o opcode original numa tabela ordenada (`bridges`, busca binária em `trap_lookup.h`).
3. `SIGTRAP` → `signal_dispatch`: registradores de TLS/relógio resolvidos localmente; `svc` vira HLE do kernel (memória, threads, sincronização,
   `svcSendSyncRequest` → `ipc.h`: fs, hid, audren, nvdrv, time, nifm, account…).
4. Otimizações por cima do trap: `tls_stubs.h` reescreve as leituras de TLS mais quentes em desvio para um stub (sem sinal);
   no 20XX, `xx_fast_clock.h` faz o mesmo com o contador (`cntvct × 4/5` = 24 MHz → 19,2 MHz).
5. Relatórios ricos de falha (registradores, pilha, `location()` em módulo+offset).

O DroidPlay faz o equivalente reescrevendo os NSO no PC (`patch_nso.py`, slots por x18). Não há ganho em trocar de loader.

## 3. 20XX não usa NVN: usa o OpenGL da NVIDIA embutido no jogo

O 20XX traz o driver OpenGL/EGL do Switch (`subsdk1`, `opengl.nss`, 14,6 MB de código) e desenha com GL. O adaptador:

- Confere o SHA-256 do `subsdk1.text` e escreve, em 42 entradas, um trampolim de 16 bytes `ldr x16,#8; br x16; .quad alvo`
  (`xx_install_hooks`, tabela gerada `xx_entries.h` com endereço + 4 opcodes esperados):
  17 `egl*` (`eglGetDisplay`, `eglInitialize`, `eglChooseConfig`, `eglCreateContext`, `eglCreateWindowSurface`, `eglMakeCurrent`,
  `eglSwapBuffers`, `eglGetProcAddress`…), 19 `gl*` exportados (`glBindTexture`, `glClear`, `glDrawElements`, `glTexSubImage2D`,
  `glViewport`…) e 6 `nv::` (`InitializeGraphics`, `SetGraphicsAllocator`… viram no-op).
- O resto do GL chega por `shim_eglGetProcAddress`: tabela de ~150 nomes → `shim_gl*` ou direto na função do host; nome desconhecido cai em
  `eglGetProcAddress`/`dlsym` do host com log `XX_GPA_FALLBACK`.
- Funções que precisam de tradução (GL desktop 4.x do Switch → GLES2/3 do Mali): DSA (`glCreateBuffers`, `glNamedBufferStorage`,
  `glMapNamedBufferRange` emulados), BC1/2/3 → RGBA8 na CPU (`bcdec`), `GL_BGRA` → RGBA, shaders `#version 120` → ESSL 1.00 (tira sufixo `f`,
  põe precisão), FBO próprio D24S8 com blit com proporção no painel (`nxcompat_video`), contador de FPS no R3.
- Remendo de jogo: `XX_DISABLE_BLOOM` troca 2 instruções em `PostProcess::postProcessImage` (main+0x1579b4) pela continuação sem bloom.
- Perfil RK3326 (`render-profile.sh`): render 640x360, `XX_FBO_RGB565`, `XX_FRAG_MEDIUMP`, `XX_NO_DISCARD`, `XX_INVALIDATE_FB`,
  `XX_VATTR_CACHE`, `XX_UNIFORM_CACHE`, `XX_TEXTURE_WORKER`, `XX_THREAD_UNLOCK`; no R36S, GPU max 520 MHz durante a sessão (`compat/r36s-gpu-session.sh`).
- Lição geral: **jogo de Switch que usa o OpenGL da NVIDIA** (não NVN) se porta trocando as entradas EGL/GL por GLES do host — muito menos trabalho que NVN.
  Teste: procurar `eglGetProcAddress`/`opengl.nss` nos símbolos de um `subsdk*`.

Estado declarado pelo autor: `testing`, "cierres al entrar en partida", perfil R36S normal pendente.

## 4. As funções `nvn_*` (runtime T2/Animal Well)

`nvn_entries.inc` (lista com ids) é gerado e não veio no pacote. Pelas referências `NI_*` no código, o runtime trata **272 funções NVN**
(lista completa em [nextos-nvn-funcoes.txt](nextos-nvn-funcoes.txt); reproduzível com
`grep -oh "NI_nvn[A-Za-z0-9_]*" *.h | sort -u` na pasta `native`). Por grupo e destino:

| Grupo (qtd. aprox.) | Exemplos | Destino |
|---|---|---|
| `*Builder*Set*/Get*` de dispositivo, pool, buffer, fila (≈30) | `nvnMemoryPoolBuilderSetStorage`, `nvnQueueBuilderSetCommandMemorySize` | **implementação original do SDK** chamada com dispositivo nulo (`nvn_original_helper` → `cotm_nvn_call_original`) |
| Estados puros (`nvn_state_helpers.inc`) | `nvnBlendStateSetBlendFunc`, `nvnColorStateSetBlendEnable`… | idem, original |
| Dispositivo (≈20) | `nvnDeviceInitialize`, `GetInteger`, `GetProcAddress`, `RegisterFastClear*`, `Set/GetWindowOriginMode`, `GetTextureHandle` | host: EGL/GLES2; `GetInteger` com respostas medidas no aparelho real (ex.: 9 = 32 unidades de textura, não o 8 do Mali) |
| Memória (`nvn_memory.h`, `nvn_pointer.h`) | `nvnMemoryPoolInitialize/Map/FlushMappedRange`, `nvnBuffer*` | host: pools como memória do processo; endereço de GPU → ponteiro |
| Descritores e amostradores | `nvnTexturePool*`, `nvnSamplerPool*`, `nvnSampler*` | host: tabelas próprias |
| Texturas (`nvn_textures.h`, 843 linhas) | `nvnTextureInitialize`, `WriteTexels`, `TextureView*`, `nvnTextureBuilder*` | host: textura GL; block-linear → linear, BC na CPU |
| Command buffer (≈70) | `nvnCommandBufferBindProgram`, `SetRenderTargets`, `ClearColor`, `DrawElements`, `UpdateUniformBuffer`, `CopyBufferToTexture` | **gravados** como registros compactos na memória de comando do jogo (`nvn_commands.h`) |
| Fila e sincronização | `nvnQueueSubmitCommands`, `FenceSync`, `PresentTexture`, `nvnSync*` | `SubmitCommands` → **replay** em GLES (`nvn_replay.h` + `nvn_render.h`, 1.821 linhas) |
| Programas (`nvn_shaders.h`) | `nvnProgramSetShaders` | código Maxwell + seção de controle (BNSH, 0x880 bytes no NVN 17.5.3 do Animal Well) **identificados por SHA-256** num catálogo gerado offline com o GLSL ES pré-traduzido; programa desconhecido = parada `ZERO_SHADER_NOT_PINNED` |
| Janela e apresentação | `nvnWindow*`, `nvnQueueAcquireTexture`, `nvnQueuePresentTexture` | `nvn_window.h` + `nvn_present.h`: SDL/EGL, ou `AW_FB_COPY` (lê o FBO e copia no `/dev/fb0` com pan) |

## 5. Como o NVN vira GLES

```
jogo: nvnBootstrapLoader / nvnDeviceGetProcAddress("nvnX")
  └─ host devolve o veneer cotm_nvnX:  mov x16,#id ; b cotm_nvn_entry          (nvn_bridge.S)
       cotm_nvn_entry: salva x0–x8, x18, q0–q7, fpcr/fpsr num quadro de 256 B → cotm_nvn_dispatch(quadro, id)
         ├─ builders/estados puros → função original do SDK (resolvida pelo lookup original)
         ├─ objetos (dispositivo, pool, textura, amostrador, programa) → tabelas do host + objetos GL
         ├─ comandos → registro compacto na memória de comando do jogo (ordem preservada)
         └─ QueueSubmitCommands → replay: cada registro vira chamadas GLES2
                (FBO por alvo, uniforms por cbuffer, programa do catálogo, draw); opção de thread GL e quadro assíncrono com fences
            QueuePresentTexture → blit para a superfície SDL/EGL ou fbdev
```

Shaders: nada é traduzido no aparelho. Um script do PC (`prepare_aw_shaders.py`, não publicado) gera `nvn_shader_sources.h` com o GLSL ES de
cada programa, os uniforms (cbuffer → `ms_<estágio>_c<n>_<vec4>`), amostradores, atributos e máscaras de varyings; no fragment, `mediump`.

## 6. O que o runtime deles já faz pelo Animal Well (medido por eles numa Mali-450, GLES2)

Tudo opt-in por variável de ambiente, no `nvn_render.h`/`nvn_async_frame.h`/`nvn_present.h`:

| Variável | O que faz | Medição deles |
|---|---|---|
| `AW_DEFERRED_PASS=1` | `SetRenderTargets` só de cor não liga nada; o FBO é ligado no 1.º draw e o `ClearColor` aplicado ali. Passe **só de clear** guarda o clear na textura e só o executa quando ela for amostrada ou no fim da lista | **31 passes só de clear por quadro = 25 ms de GPU** com todos os draws pulados |
| `AW_FLUID_JACOBI_KEEP=k` (ímpar) | roda só k das **15 iterações Jacobi** da pressão do fluido (320x180), partindo do quadro anterior | 15 iterações = 62 ms/quadro |
| `AW_BLOOM_KEEP=k` | k das 3+3 iterações de blur do bloom (fragments 26/28 do catálogo deles) | — |
| `AW_HALF_RATE=lista` | os fragments listados só rodam em quadros pares; o alvo mantém o resultado anterior | — |
| `AW_PASS_STATS=1` | assinatura por passe (registros + bytes + texturas lidas) para achar passes reaproveitáveis entre quadros | — |
| `AW_WINDOW_HALF=1`, `AW_FB_COPY=1` | janela final em meia resolução; apresentação por cópia no fbdev (o `eglSwapBuffers` da Mali fbdev esperava 1–2 vsyncs) | swap 16–33 ms |
| `aw_float_emu.h` | RG16F/RGBA16F do fluido guardados em RGBA8 (8.8 com sinal) com variantes de shader | só porque a Mali-450 não tem float |

## 7. Comparação com o nosso `src/dmlinux/front_linux.c`

O `front_linux.c` não traduz NVN: é a ponta de saída do DroidPlay (o NVN → Vulkan está no `gfx_vk*.c` do DroidPlay, no WSL).

| Assunto | Nosso (DroidPlay + `front_linux.c`) | NextOS (runtime T2/AW) |
|---|---|---|
| Loader | NSO reescrito no PC (`patch_nso.py`), slots por x18 | NSO original, traps `brk` + stubs de TLS em tempo de carga |
| API alvo | Vulkan 1.1–1.3 (RG43H), 1.0 sem WSI (R36S) | GLES2 (EGL/SDL ou fbdev) |
| Shaders | 46 SPIR-V gerados no PC (`dmsh_xlate`) | GLSL ES 1.00 pré-traduzido, embutido, casado por SHA-256 |
| Apresentação | `present()`: blit na swapchain `VK_KHR_display`; `present_drm()`: blit → buffer → dumb buffer + page flip | SDL/EGL; `AW_FB_COPY`: `glReadPixels` → `/dev/fb0` + `FBIOPAN_DISPLAY` — mesma ideia do nosso `present_drm` |
| Proporção/escala | blit com proporção, `DM_FRONT_FILTER`, `DM_AW_FINAL_DIV` | `nxcompat_video` (aspect preserve/stretch), `AW_WINDOW_HALF` |
| Controle | evdev direto, mapa por posição, Select+Start | `nxinput` (SDL/gptokeyb, `gamecontrollerdb`), corda de saída |
| Passes do jogo | todos executados, `LOAD/STORE` + `GENERAL` (barreira estreita opcional `DM_VK_NARROW_PASS`) | clears adiados, iterações de fluido/bloom cortáveis, meia taxa |
| Desempenho medido | RG43H ~15–20 q/s (GPU 40–48 ms); R36S ~7–9 q/s | não publicado para o AW (sem release); só números da Mali-450 acima |

## 8. Proposta: o que reaproveitar

Em ordem de custo/benefício. Nenhum item exige trocar de runtime.

1. **Passes só de clear (prioridade 1, hipótese mais forte).** Nosso diário mede ~60 passes por quadro, os triviais a 0,5–0,8 ms, e concluiu "custo
   fixo por passe". A NextOS achou 31 passes só de clear por quadro no mesmo jogo. Teste discriminante antes de mexer: no dump de um quadro
   (`DM_VK_DUMP`/`prof_now`), contar render passes sem draw. Se forem ~30, implementar no replay do DroidPlay (novo patch no `apply-patches.py`,
   variável própria, padrão desligado): passe sem draw não abre render pass; o clear vira `loadOp=CLEAR` do próximo passe que usar o alvo,
   ou `vkCmdClearColorImage` só quando a textura for amostrada antes disso. Ganho esperado: até ~30 × 0,5 ms no RG43H.
2. **Cortes do jogo por variável (prioridade 2, para o R36S).** Iterações Jacobi (15 → 5 ou 3), blur do bloom (3 → 1), efeitos em meia taxa.
   No nosso replay os shaders são identificados por hash, não pelo índice deles (26/28): achar o Jacobi pelo padrão (15 passes seguidos 320x180
   do mesmo fragment em pingue-pongue) e o bloom pelos pares horizontal/vertical, e pular o draw por hash. Muda a imagem (fluido menos
   convergido), então exige conferência visual do doster00. É o que faltava para "30 q/s exigiria reescrever shaders" no R36S.
3. **Assinatura de passe reaproveitável (`AW_PASS_STATS`)** — só como diagnóstico, para medir quantos passes se repetem entre quadros; não aplicar sem medir.
4. **Lançador do R36S:** a sessão de GPU 520 MHz com restauração (`r36s-gpu-session.sh`) e o padrão `flock` + governadores restaurados no `trap`.
   Conferir se o dArkOS do R36S expõe 520 MHz em `available_frequencies` antes.
5. **Distribuição (seção 6 do `SWITCH-RETOMADA.md`):** o preparador deles prova o modelo no console — Python standalone (`python-build-standalone`
   3.12) + wheels `cryptography`/`lz4` aarch64, decifra o NSP com as chaves do usuário, `bktr` para atualização, blocos de 8 MiB retomáveis, hash
   de cada módulo antes de aceitar, barra de progresso em C com cancelamento por Select+Start. Pode substituir o `nx_extract` (.NET) no console.
   O que continua sem equivalente: a tradução dos shaders (`dmsh_xlate` é .NET). Diferença de política: eles empacotam NSP e chaves; nós não.
6. **Não reaproveitar agora:** o backend GLES inteiro. Daria o caminho do R36S sem Vulkan, mas a ponte deles fala com o loader deles (quadro de 256 B,
   lookup original pelo slot do SDK 17.5.3) e não com o host do DroidPlay, o catálogo de shaders do Animal Well não foi publicado (teríamos de
   gerar GLSL ES a partir dos nossos 46 SPIR-V, por exemplo com spirv-cross) e o binário viraria GPL3. Reavaliar só se os itens 1–2 não levarem
   o R36S a uma taxa jogável. `aw_float_emu` só faria sentido nesse caminho (G31/G52 têm RG16F).

Próximo passo concreto: item 1 (contagem de passes só de clear num dump do RG43H).
