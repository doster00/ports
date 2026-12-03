# Estado do projeto

- Atualizado em: 02/12/2026 (tarde: doster00 jogou no RG43H depois da correção 12 e disse "me parece funcionando perfeitamente").
- Objetivo e critério de conclusão: Aggelos (1, Switch 1.0.2) jogável no RG43H, depois R36S; imagem, som, controle e saves confirmados pelo doster00.
  Aggelos 2 fica para depois (mesmos NSPs em Downloads, não extraído).
- Entrada: `C:\Users\usuario\Downloads\Aggelos [NSP]` (torrent: **estudo apenas, nunca distribuir**). Base `010004D00A9C0000` v0 + atualização v131072.

## Situação

| Item | Estado | Evidência |
|---|---|---|
| Boot até jogabilidade no RG43H | **ok, confirmado pelo doster00** (fechava ao sair da 1.ª sala; correção 12 resolveu) | título → menu → saves → dificuldade → abertura → casa do herói, andando com o direcional injetado (`captures/nav2/sheet.png`, `captures/launcher/sheet.png`) |
| Imagem | ok por captura, **falta o doster00 ver** | orientação, letterbox 16:9 no 1024x768, sem borda (1280x720 → blit) |
| Desempenho | título/dificuldade 60 fps; **menus e jogo 30,0 fps** | ver "Ritmo" abaixo |
| Som | áudio roda (audren REV5, PCM16, `peak≈7500`), **falta o doster00 ouvir** | `AUDREN_HOST_PROFILE` |
| Controle | navegação por injeção funcionou (START, botão direito confirma, direcional); **mapa físico não validado** | regra: só o doster00 valida mapa |
| Saves | pasta `saves/` aberta pelo jogo (`curseur.ini`); salvar/carregar partida **não testado** | |
| Memória | RSS ~330 MB (era 830 MB antes do zero preguiçoso da .bss) | `reports/mem.log` |
| Sair (Select+Start 0,6 s) | vem ligado no runtime, **não testado** | |
| Vídeos (`movie::`, subsdk1) | não apareceram até a casa; sem shim | |

No console (RG43H, $CONSOLE_IP): `/roms/ports/Aggelos.sh` + `/roms/ports/aggelos/{bin,data,saves}` instalados (data = dados do doster00).

## Como funciona (rota)

Runtime NextOS/PortCompat do adaptador 20XX (GPL3, `src/nextos/`, sem edição): carrega os NSO originais em endereço fixo,
`svc`/TLS por trap, HLE de serviços. As mudanças do Aggelos são substituições de texto conferidas em `src/tools/build.py`
(cada âncora com contagem esperada) e cabeçalhos em `src/agg/`. Base escolhida em vez do DroidPlay porque este não tem camada EGL/GL;
o `main` usa de fato só acc, audren, fsp-srv, hid, appletOE, vi, nvdrv (pelo GL) e multimedia, todos já no runtime menos `movie`.

- `src/tools/prepare.py`: segmentos, `image_table.h`, contrato (NPDM, SHA, memset do nnSdk **e do rtld**), `xx_entries.h`
  (53 ganchos: 47 EGL/GL do `subsdk0`=opengl + 6 `nv::`), `aggelos_glew.h` + `agg_lazy.S` (2.413 ponteiros `__glew*`).
- `src/tools/mkromfs.py`: RomFS cru padrão (o `--romfs-image` do nx_extract é formato próprio `DMORFS1`). RomFS = `Aggelos.dat`
  (Clickteam "CRUF", 90 MB, chunks zlib; app 384x216 a 60 fps) + `Roboto-Regular.ttf`. Shaders = texto GLSL dentro do `main`.
- `scripts/wsl/preparar.sh`: NSP → `build/guest` + `romfs.section` (reproduzível, SHA do RomFS `3f0f1b84…`).
- `scripts/wsl/build.sh`: Zig 0.14.1, `-mcpu=cortex_a53`, sysroot trixie só para cabeçalhos, SDL2 do BSP.
- `scripts/deploy-test.sh` + `dist/test/run-test.sh` (agenda `AGG_INPUT`/`AGG_SHOTS`, `AGG_PERF_AT`, `AGG_PERF_G`) e
  `dist/test/run-launcher.sh`; `scripts/sheet.py` e `scripts/rgb2png.py` para as capturas.

Correções que fizeram o jogo chegar à jogabilidade (na ordem em que apareceram):
1. `ICommonStateGetter` 60/61 (resolução padrão + evento), `ISelfController` sem saída → sucesso (`src/agg/aggelos_ipc.h`).
2. GLEW do Clickteam chama GL 4.x sem checar: guest vê GL 4.5 + extensões ARB que o GLES 3.2 cobre; ponteiros `__glew*` que o
   `glewInit` não carrega viram trampolins preguiçosos (resolvem no 1.º uso; ausentes = stub que loga `AGG_GL_NULL_CALL`).
   Preenchimento no 1.º `eglGetProcAddress`, porque o **rtld zera a .bss do main depois do loader**.
3. Shaders GLSL 450/150 → ESSL 300 (`aggelos_shader.h`): compila como está; se falhar, inteiros de comparação viram float.
4. `glClipControl(UPPER_LEFT)` → `glClipControlEXT` do Mali; quad de apresentação com V invertido (`AGG_FLIP_Y=0` desliga).
5. Leitura única de 90 MB do `Aggelos.dat` (limite do runtime 64 MiB → 1 GiB).
6. audren REV5 = layout REV4 + RendererInfo; PCM16 na REV5; `context` do wave buffer ignorado no PCM.
7. Vibração zero repetida não faz ida e volta ao SDL (era o que derrubava para 9 fps).
8. Zero preguiçoso (`madvise`) também no `memset` do rtld e no `main.data.seg` (.bss 504 MiB): RSS 830 → 330 MB.
9. Resolução: o runtime Clickteam assume 1280x720; outro valor escala duas vezes (sobra borda). Fixo 1280x720 + blit.
10. `AGG_FLUSH_EVERY=16`: o Mali percorre uma lista por render pass a cada draw (custo quadrático; 73% da thread no menu);
    `glFlush` a cada 16 draws: draws 10,8 → 5,2 ms/quadro, CPU da thread 65% → 30%.
11. Cache de `glTexParameteri` por textura (o jogo reaplica filtros a cada sprite): funciona, sem ganho medido; mantido (`AGG_TEXPARAM_CACHE=0` desliga).
12. Troca de sala fechava o jogo (`STOP AUDREN_STOP_PENDING_WAVES_REQUIRED`, relato do doster00 02/12, `log.txt` do console):
    o Clickteam para vozes com wave buffers na fila; agora a fila é descartada como no servidor do Switch
    (cópia da lógica do bloco `ANIMAL_WELL_SHADERS`, log `AGG_AUDIO_STOP_FLUSH`). Binário sha256 `01c82d23…` instalado;
    o anterior ficou em `bin/aggelos-nx.before-stopflush`. doster00 confirmou: passa da sala e o jogo parece funcionar perfeitamente.

13. **Apresentação em thread própria** (técnica do Crypt Custodian, `src/agg/agg_present.h`, `AGG_PRESENT_THREAD=0` desliga): binário `81c5e9bd…` instalado no RG43H.
    O fps não muda (jogo limitado a 30 pelo próprio sono, título 60), mas a thread principal gasta 0,9 ms em vez de 6,5 ms por quadro no swap/blit
    (`experiments/2026-12-02-present-thread.md`). Útil para o R36S. Falta o doster00 jogar e dizer se sentiu atraso nos controles.

## Ritmo (resolvido na prática)

O doster00 jogou e não viu lentidão ("funcionando perfeitamente"): os 30 fps do jogo são do próprio jogo. Detalhes da medição:

Nos menus e no jogo o próprio jogo chama `SleepThread` ~17,8 ms por quadro (ms inteiros) com ~10 ms de trabalho: ele mira 33 ms.
No título não dorme (60 fps). Contador confere (19,2 MHz), `eglSwapInterval` nunca é chamado, vsync não é o limite
(`AGG_WAIT_STATS=1` mede). App header: 384x216, **60 fps**. Hipótese: o Clickteam ajusta a taxa por frame/evento.
**Teste decisivo: o doster00 jogar e dizer se a velocidade do jogo está normal** (se estiver lenta, investigar o cálculo do sono no `main`).

## Próximo passo

1. Confirmado pelo doster00 no RG43H (02/12, avaliação geral "funcionando perfeitamente"). Não citados um a um: salvar/carregar e Select+Start.
2. R36S (Mali-G31, 895 MB, IP a confirmar): conferir `GL_EXT_clip_control` no driver (sem ele a imagem sai invertida; alternativa
   é inverter no blit/FBO), memória (esperado ~430 MB, cabe), tempo de CPU por quadro (A35 ~2× mais lento: ~20 ms de 33 ms)
   e o G31 desenhando 1280x720. kmsgrab não funciona lá: captura por `glReadPixels` no swap.
3. Pacote para distribuir: só `bin/`, `Aggelos.sh`, README, fontes GPL3; os dados saem do `preparar.sh` de quem tem o jogo.

- 02/12/2026 (noite): doster00 jogou Aggelos no RG43H com a apresentação em thread e disse que ficou ótimo (sem queixa de ritmo/atraso). Próximo: avaliar no R36S (IP não respondeu na 1.ª tentativa: $CONSOLE_IP/1.8/1.10).

- 02/12/2026 (noite, 2): **fechava ao entrar na floresta após o castelo** (relato do doster00). `log.txt`: `STOP status=INVALID_SAVE_WRITE`
  ao gravar `saves/gotosub27.mfs` (ficou com 0 bytes). Causa: `SAVE_DATA_SIZE` do runtime = 1 MiB por arquivo e o save de sala passa disso
  (o `gotosub26.mfs` já tem 476 KB). Correção 14: âncora em `build.py` sobe o limite para 64 MiB. Binário `62f1ee0f…` instalado no RG43H
  ($CONSOLE_IP); anterior em `bin/aggelos-nx.before-save64m`. Falta o doster00 passar pela floresta.
- 02/12/2026 (noite, 3): com a correção 14 a floresta não fecha mais (doster00). **Queda de fps lá**: XX_FPS ~15 com CPU (<3% por thread) e GPU (6%)
  ociosas; amostragem de `/proc/*/syscall`: thread principal quase sempre em `clock_nanosleep` → o jogo está dormindo além da conta, não falta força.
  `port.env` no console agora tem `AGG_WAIT_STATS=1` (log `AGG_WAITS` a cada 2 s) para medir o sono pedido na próxima sessão de jogo.
- 02/12/2026 (noite, 4): **queda na floresta medida de novo — correção do item anterior**: a thread principal está a **98% de CPU**
  (a leitura de top/syscall anterior enganou). `AGG_WAITS`: o jogo quase não dorme (4–9 sonos/2 s), 12–16 fps.
  `perf record -t` (main): ~45% em `main.text+0x1348a0..0x134950` e `+0x1374c0..0x137584` = laços do motor de eventos do Clickteam
  percorrendo a lista ligada de objetos (`[obj,#30]` = próximo). `perf stat`: **IPC 0,15**, 38 M faltas de L1 em 3 s, poucas de TLB →
  preso na latência da RAM. CPU 2,016 GHz `performance`, DMC 798 MHz `performance`, GPU 900 MHz, sem THP no kernel.
  Conclusão: limite do A53 em ordem com esse volume de objetos, não do adaptador. Hipótese não descartada: objetos a mais por algo nosso
  (ex.: objetos que deviam sumir). Próximo, se valer: contar objetos da cena (tamanho da lista) e comparar com sala leve; prefetch no laço = patch no main.
- 02/12/2026 (noite, 5): **objetos contados** (`experiments/2026-12-02-floresta-objetos.md`, leitura de `/proc/PID/mem`, sem patch).
  Área inicial: 549 objetos, 30 fps, IPC 0,37, ~83 mil faltas de L2 por quadro. Vila da floresta: 1.421 objetos, 750 deles "obstacle"
  (grade de colisão 32x32 do próprio nível, número fixo), 15–17 fps, thread a 100%, IPC 0,16–0,19, ~365 mil faltas de L2 por quadro
  (≈ o quadro inteiro em latência de RAM). Memória comum (`rw-p`), nenhum objeto sobrando: **não é culpa do adaptador**.
  doster00: área inicial ok, problema da floresta em diante. Única tentativa que resta: `prfm` do próximo objeto nos laços 0x81388a0/0x813b4c0
  (patch no `main`, medir com `scripts/console/floresta-perf.sh`). Saves do doster00 intocados (testes usam cópia em `/tmp`).
- 02/12/2026 (noite, 6): **prfm nos laços do motor de eventos** (`AGG_PREFETCH`, trampolins no fim da sobra do `main.text`, ver
  `experiments/2026-12-02-floresta-objetos.md`). Trabalho por quadro na floresta −12% (49 → 43 ms; layout lento 57 → 48 ms, 17 → 20 fps).
  Não chega a 30 fps (precisa < 33 ms). O fps é quantizado pelo jogo (múltiplos de 16,7 ms) e o layout de memória muda entre execuções
  (`rh=0x1003c…` lento × `0x105f8…` rápido): comparar só trabalho/quadro no mesmo layout. Binário `431887bc…` instalado
  (anterior `bin/aggelos-nx.before-prefetch` = `62f1ee0f…`), `AGG_PREFETCH=7` no `port.env` do console (padrão do código ainda 0).
  Falta o doster00 jogar a floresta e confirmar; aprovado → padrão 7 no código.

- 02/12/2026 (noite, 7): **`AGG_PREFETCH` aprovado pelo doster00 → padrão 7 no código** (`src/agg/aggelos_shims.h`; `AGG_PREFETCH=0` desliga).
  Recompilado: binário `85eed942…`, instalado no RG43H ($CONSOLE_IP; anterior `bin/aggelos-nx.before-default7` = `431887bc…`;
  `AGG_PREFETCH` tirado do `port.env`, backup `port.env.before-default7`). Teste de 25 s: `AGG_PREFETCH bits=5` + `bits=2` (= máscara 7 pelo padrão), título 60 fps, ES religado.
  `src/nextos/native` e `src/nextos` do Aggelos e do Crypt Custodian são **idênticas** (`diff -rq`), mesma `PROCEDENCIA.md`: 20XX da NextOS, commit `c0f07d94`, GPL3.
- 02/12/2026 (noite, 8): **1.º teste no R36S** ($CONSOLE_IP, `dArkOSen-r36`, Mali-G31, 895 MB). Instalados `/roms/ports/aggelos/{bin,data,saves}` (dados copiados do RG43H,
  `romfs.section` mesmo SHA `3f0f1b84…`) + `/roms/ports/Aggelos.sh`. Boot ok: título **~60 fps** (43–38 no início, depois estável), áudio sem underrun
  (`underrun-frames=0`), sem STOP. Atenção: `AGG_CLIP_CONTROL host=ausente` (driver sem `GL_EXT_clip_control`) → **orientação da imagem não verificada**
  (kmsgrab não captura no R36S; o doster00 precisa olhar, ou capturar por `glReadPixels`). RSS 633 MB (esperado ~430). Falta: menus/jogo (30 fps esperado), floresta, controle.
- 02/12/2026 (noite, 9): **R36S: "New Game" fecha** (relato do doster00). `log.txt`: `T2_MEMORY_FLOOR_HIT available-MiB=14 floor=48 action=exit` (`STOP T2_MEMORY_FLOOR`, saída 26).
  Em ~10 s após o New Game o `VmRSS` vai de ~317 para 650–800 MB (RAM total 895 MB). Com `T2_MEMORY_FLOOR_MIB=8` o kernel mata por OOM (`EXIT=137`, oom-killer no dmesg),
  então é falta real, não só piso conservador. **Os ~400 MB não aparecem no `smaps`** do processo (soma 250 MB no pico; anônimo 186 MB, libmali 23 MB): memória fora do mapeamento
  do guest, provável GPU/driver Mali (texturas/FBOs do 1.º nível; o RG43H tem 2 GB e não sente). Pico é transitório (~3–10 s) e volta para ~400 MB.
  Próximo: contar `glTexImage2D`/`glRenderbufferStorage`/FBOs por tamanho durante o New Game (log nos ganchos do `aggelos_shims.h`) para achar quem pesa; mitigações candidatas:
  texturas pela metade (como o `texhalf` do Hades), sem mipmaps, FBOs menores, `glFlush`/`glFinish` + liberar antes de criar. Sessões/testes: scripts de amostragem estavam em /tmp do console (não gravados).
- 02/12/2026 (noite, 10): **R36S: New Game corrigido (memória)**. Medido (`experiments/2026-12-02-r36s-newgame-mem.md`): os ~400 MB eram do driver Mali
  (`gpu_memory` 13,7 mil → 92–104 mil páginas), não de objetos GL (contagem `AGG_GLMEM=1`: só ~42 MB vivos). Causa: `glTexSubImage2D` no atlas 2048x2048
  com draws pendentes → o Mali copia a textura inteira a cada atualização. Correção 15: `glFinish` antes da atualização de textura ≥ 4 MiB se houve draw
  (`AGG_TEXSUB_SYNC`, padrão 2; `=0` desliga). Pico do Mali 24 mil páginas, RSS máx. 454 MB, MemAvailable mín. ~400 MB, 95 s até o jogo sem OOM.
  Binário `0fd15e89…` instalado **só no R36S** (anterior em `bin/aggelos-nx.before-glmem` = `85eed942…`). Abertura 19–30 fps.
  Falta: doster00 iniciar o New Game e jogar no R36S (orientação da imagem sem clip control ainda não vista); levar o binário ao RG43H após confirmação.
- 02/12/2026 (noite, 11): **R36S: doster00 jogando a floresta, reclama de fps baixo.** Sessão viva medida sem parar o jogo (`log.txt`, 448 amostras XX_FPS):
  ~90% a 30 fps; dois trechos de queda: 19–25 fps (~10 s) e **12–17 fps (~14 s)**, depois volta a 30. Mesmo padrão do RG43H (vila da floresta,
  1.421 objetos/750 "obstacle", laço do motor de eventos preso em latência de RAM, já com `AGG_PREFETCH=7`). No momento da medição: 30 fps,
  main 36% CPU, IPC 0,28. CPU 1296 MHz `performance` (há 1368 disponível, +5%, não muda a ordem de grandeza), DMC 786 MHz (máx.), GPU 520/600 MHz (GPU não é o gargalo).
  Conclusão: limite de CPU/RAM do A35, não do adaptador; só reduzir trabalho do motor (ex.: pular laços de colisão de "obstacle" fora da tela) poderia ajudar — patch arriscado no `main`.
- 02/12/2026 (noite, 12): **filtro de colisão `AGG_COLFILT`** (condição "colide com" em `0x8138710` só recebe os "obstacle" próximos do sujeito;
  `experiments/2026-12-02-floresta-colfilt.md`). R36S, vila da floresta: 750 → ~9 candidatos por chamada, sem crash, faltas de L2 −30%,
  mas só **13,6 → 14,3 fps (+5%)**: o laço era ~12% da thread. Padrão desligado (`AGG_COLFILT=1` liga). Binário `30f0aea9…` instalado no R36S
  (anterior `bin/aggelos-nx.before-colfilt` = `0fd15e89…`; com o filtro desligado é o mesmo comportamento). RG43H não respondeu (não medido lá).
  Próximo alvo possível: `0x8161570` (seleção de objetos, ~9%) e laço 2 `0x813b4c0` (~8%); 30 fps na floresta continua fora de alcance.
- 02/12/2026 (noite, 13): **origem dos laços `0x8161570`/`0x813b4c0` achada** (`experiments/2026-12-02-floresta-selstat.md`, instrumentação `AGG_SELSTAT=1`,
  desligada por padrão). Vila da floresta, R36S: ~51 mil objetos percorridos por quadro em "selecionar objetos"; metade vem da condição
  `grupo qualificador 0 . Valor A = 0` (31,5×/quadro, 790 objetos, 750 deles "obstacle"), e **os 790 têm A = 0** — o filtro não descarta nada.
  Corte semântico não é seguro (A pode mudar por ação); acelerar os laços renderia no máximo ~+10% (≈15–16 fps). Nada implementado;
  R36S de volta ao binário `30f0aea9…` (teste foi `9f90ec7c…`). Recomendação: encerrar a otimização da floresta no R36S.

- 03/12/2026, R36S $CONSOLE_IP, binário 30f0aea9. Vila reproduzida com cópia do save e AGG_FLUSH_EVERY=16 como no lançador. Seis amostras consecutivas antes do teste: 14,6–15,6 FPS. Experimento isolado no processo: limitar a lista do tipo 4310 aos 17 blocos com sprite ativo (750 no total) levou a 20,0–20,1 FPS em dez amostras. Isso altera a seleção de objetos e não serve como correção de colisões. Nenhuma mudança instalada. Meta de 30 FPS pendente.

- 03/12/2026, perfil pareado no R36S: vila com 750 blocos ~66,5 ms/quadro (eventos 36,7 ms de CPU, desenho 16,1); com 17 blocos ~50,1 ms (eventos 11,8, desenho 16,2 incluindo 11,2 no Mali, callback 3,4, outras pilhas 4,2 e ~14,5 fora da CPU). Segunda coleta: ~13 ms/quadro em clock_nanosleep com 17, ~2 ms com 750. Sem correção instalada. Evidência: [perfil dos 17 blocos](experiments/2026-12-03-floresta-17-perfil.md).

- 03/12/2026, eventos da vila por condição/ação (mesmas pilhas, sem coleta nova): dos 36,7 ms, valor alterável (`grupo0.A = 0`) 12,7; "colide com" 7,3; ações 5,2; colisão via grupo 2,6; `0x8139e00` 2,3; resto ~6,6. Quatro condições do grupo 0 explicam 23,6 dos 24,9 ms dos blocos. Teto sem os blocos = 20 FPS; 30 FPS exigiria eventos ≲6 ms. Nenhuma otimização aplicada. Evidência: [eventos por condição](experiments/2026-12-03-floresta-eventos-por-condicao.md), `scripts/eventos-por-condicao.py`.

- 03/12/2026, **AGG_EVFAST** (lista compacta do grupo 0 + prefetch no valor alterável e no "colide com", `src/agg/agg_evfast.h`, padrão desligado). Verificação contra o original com 750 blocos: 1,04 M comparações, **0 divergências**. Ganho: −7% de ciclos, 15,0 → ~15,5 FPS (~64 ms/quadro). **Meta de ≤50 ms não atingida.** Binário `1197d2fe…` só como `bin/aggelos-nx.evfast` no R36S; o instalado continua `30f0aea9…`. Evidência: [evfast](experiments/2026-12-03-evfast.md).
- 03/12/2026, a pedido do doster00 (risco de colisão aceito): **instalado no R36S** o binário `48e39d78…` com `port.env` = `export AGG_EVFAST=1 AGG_EVSKIP=1 AGG_COLFILT=1` (sem `export` o Aggelos.sh não repassava: 1.ª tentativa ficou inativa). `AGG_EVSKIP`: em tipos com 128 objetos ou mais, só os objetos com sprite ativo entram na seleção do grupo. Isso muda a semântica (critério do teste de 20 FPS). Ainda não medido na vila. Para desfazer: `rm port.env` (ou só `AGG_EVSKIP=0`); o binário anterior está em `bin/aggelos-nx.before-evskip` (`30f0aea9…`). Falta o doster00 jogar e relatar FPS e colisões.
