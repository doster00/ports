# Souldiers: estado (25/12/2026)

- Meta: jogável no **R36S** (<ip-do-console> em 23/12; já foi <ip-do-console>; dArkOS, 895 MB). Som sempre em **volume 0** nos testes (pedido do usuário em 20/12).
- Jogo: GOG `setup_souldiers_testks_(85858).exe`, sha256 e6da5fbc..., assinatura da GOG válida. Extraído em `~/gk/souldiers-gog` (WSL).
- Engine: Unity **2019.4.32f1 Mono**, Windows x64, D3D11, URP 2D 7.x, Addressables (1460 bundles, 341 cenas), PlayMaker, base 640x360.
- Rota: pmunity `android` armv7, tag `last-armhf` (`experiments/port-check.txt`). Código descompilado em `~/gk/decomp/souldiers`.
- Loja: GOG Galaxy só para login e conquistas; o jogo não checa licença.

## RG52 Mini: imagem pequena no canto inferior esquerdo (25/12/2026)

**Sintoma (usuário):** no RG52 a tela fica pequena no canto inferior esquerdo. Sem log do aparelho.
**Causa provável (lida no código, não medida):** `DataManager.InitResolution` chama `Screen.SetResolution(640*N, 360*N)` com o N salvo
(`m_iWindowSizeMultiplier`); com N=1 (ex.: save vindo do R36S) o quadro 640x360 fica no canto da superfície 1280x720. O R36S esconde: lá a janela já é 640x360.
**Correção:** `UA_RENDER_SIZE=640x360` no `port.env` (pacote e `scripts/package.sh`): o Unity só enxerga 640x360 e a GPU amplia. Cálculo conferido
no PC para 8 painéis (640x480 não muda). Pacote `dist/souldiers.zip` 7f1a17ed… (só o `port.env` mudou; anterior em `build/souldiers.before-rendersize.zip`).
Custo: imagem menos nítida que 720p nativo. Alternativa nativa: `UA_RENDER_SIZE` vazio + resolução x2 nas opções de vídeo do jogo.
**Não testado no RG52.** Se persistir: `log.txt`, linhas `[display]` e `Optimal resolution found`.

## Travadas de primeiro uso (madrugada de 25/12/2026)

**Causa, no log da sessão real do usuário (24/12 à noite, `captures/user-24dez-noite/`):** 200-950 ms quase a cada 10 s, sempre custo de primeira vez:
JIT (~700 métodos novos em 5 min), efeitos, camadas de interface, diálogos (0,06-0,32 s) e ativação de sala (956 ms).
**No console e no pacote:**
- `data/jitwarm-seed.txt` (20130 métodos), feito **do jogo do próprio usuário** por `pmu jitwarm-seed` no `post_install.sh`. Não distribuir.
  16 mil métodos compilados em ~35 s numa thread à parte durante a carga; carga não ficou mais longa; ~+10 MB de swap.
- `SoFx`: mais 18 efeitos e 2 camadas na tela de carga. APK `build/Souldiers-r1.apk` 94e3fd71….

| rodada (instalação nova, mesmo roteiro, `clean.py`) | fps | > 100 ms/min | pior |
|---|---|---|---|
| q1: m1 sem lista (console frio) | 23,2 | 4,4 | 293 |
| q2: m1 + lista (console menos frio) | 23,2 | 0,9 | 125 |
| q4: r1 sem lista (quente) | 20,5 | 14,6 | 340 |
| q6: m1 + lista (quente) | 20,6 | 10,0 | 203 |
| **q3 / q5: r1 + lista (quente)** | 21,1 / 21,0 | 7,9 / 6,0 | 146 / 140 |

- A lista reduz a pior travada nos dois estados térmicos (340 -> 140; 293 -> 125). O ganho do r1 sobre o m1 é pequeno e tem 1 rodada só do lado m1.
- O calor sozinho custa ~2 fps e triplica as travadas: só comparar rodadas no mesmo estado térmico.
- **Restam:** diálogos e ativação de sala (não cobertos pelo roteiro). O caminho "atualizar" de quem já instalou não gera a lista.
- Voltar no console: `Souldiers.apk.bak-20261225-m1` e apagar `data/jitwarm-seed.txt`. Dados do usuário em `/roms/so-user-25dez` (save conferido igual).
- Pacote `dist/souldiers.zip` 6f33d1e1… (anterior `build/souldiers.before-25dez.zip`); geração da lista conferida no PC, **instalação do zero não testada**.
- **Falta o usuário:** jogar e dizer se as travadas diminuíram.

## Microtravamentos: quadros regulares (24/12/2026)

**Sintoma (usuário):** "micro travamentos como se alguma thread esperasse alguma coisa". Era isso: a `UnityGfxDeviceW` ficava presa no
`eglSwapBuffers` do Mali (GBM) até a GPU acabar, a `UnityMain` esperava em `GfxDeviceClient::WaitForPendingPresent`, e os quadros alternavam
33 e 67 ms (a média de ~20 fps escondia).

**No console e no pacote (R36S, <= 1126 MB):** `UA_PRESENT_THREAD=1 UA_GL_REC=auto UA_JIT_WARM_THREAD=1` (console: `port.env`; pacote: launcher).
Só as duas primeiras juntas resolvem (n4, só a primeira: variação 18,9 ms).
| rodada (sem as capturas do roteiro, `scripts/clean.py`) | fps | variação mediana entre quadros | quadros > 80 ms/min | > 100 ms/min | pior |
|---|---|---|---|---|---|
| n0, base (1 rodada) | 20,1 | 28,4 ms | 42 | 7,4 | 254 |
| m1 / p1 / p2, final (3 rodadas) | 21,0 / 20,9 / 21,1 | 6,7 / 7,4 / 7,2 ms | 21 / 23 / 12 | 6,0 / 9,7 / 2,6 | 154 / 266 / 200 |

- **Provado:** variação ~4x menor; quadros > 80 ms pela metade; travada da partícula da caverna (+27 s) ausente nas 3 rodadas.
- **Não provado:** queda nas travadas > 100 ms (dentro do ruído, base com 1 rodada só). fps médio ~+1. Restam 100-260 ms no primeiro golpe.
- `ua_host` 2a76040a… (`src/ua_host-presentaspect.py`): thread de apresentação com `UA_ASPECT`, `UA_FRAME_LOG`, sonda de `.cctor` do 2019.4.32f1,
  métodos em espera retomados 1 quadro em 3 (era 1 em 30: ~12 min para a fila).
- `Souldiers.apk` = `build/Souldiers-m1.apk` 1d96a0ce… (só o SoMaps.dll mudou desde o f5):
  - `SoFx`: efeitos e camadas carregados na tela de carga, histórico em `so_seen.txt` (`SO_FX=0` desliga).
  - `SoJit` + `SoCctors`: 286 construtores estáticos puros rodados na carga (~1,3 s), lista conferida no IL por `scripts/cctors/run.sh` (`SO_JIT=0`).
  - `SO_MAXDT=100`: o jogo recuperava até 0,3 s de movimento após um quadro longo, e o seguinte travava também; agora 0,1 s (abaixo de 10 fps fica lento).
  - `SO_PROPCULL=1`; `AudioInstance.Update` só quando em uso; o LUT não consulta mais texturas inexistentes. Os 8 erros por quadro que este arquivo
    atribuía ao URP eram do nosso `SoPerf` (log 81 mil -> mil linhas).
- **Descartado:** `SO_SHWARM=1` (WarmupAllShaders: +116 s de carga, +80 MB de swap, sem ganho); `SO_ACTORS=1`; `vsyncpace.so` (SIGABRT na carga, 1 rodada,
  causa não investigada). `UA_AUDIO_RATE=24000`: mixer do FMOD 22 -> 11% de CPU, fps no ruído; desligado, falta ouvir.
- **Cuidado ao medir:** a captura do roteiro (`shot`) trava 200-600 ms; `playsum.py` a conta, `clean.py` não. Não usar JIT_LOG + HITCH_TRACE + PROF juntos.
- `scripts/hitchgfx.py`: pilha nativa da thread gráfica com os símbolos do Unity.

Voltar: `Souldiers.apk.bak-20261224-c1`, `ua_host.bak-20261224`, `port.env.bak-20261224` no console. Save do usuário igual à cópia `/roms/so-user-24dez`.
Pacote `dist/souldiers.zip` 6e73fc7e… (anterior em `build/souldiers-20261223.zip`); **instalação do zero não testada**.
**Falta o usuário:** fluidez, imagem, som e controle na tela; abertura pelo menu do ES (os testes chamaram o mesmo `Souldiers.sh` por ssh).

## Tela branca na abertura e carga (23/12/2026)

**Sintoma (usuário):** "só uma tela branca quando abro". Era o vídeo de abertura (logo `retroforgelogo_white.webm` 6,5 s e
`AnimeVideo.webm` 46 s, ambos VP8 1920x1080 soltos em `StreamingAssets`, tocados por URL) **sempre branco**: a captura t2 de 20/12
já mostrava. Antes dele, ~100 s de carga (capa, depois preto). Passa-se o vídeo com B (Start/A não fazem nada no aviso de save).

**Causa (provada por A/B com captura):** o `Hidden/VideoDecodeAndroid` que o pmunity gera escreve `SV_Target0.w = _AlphaParam`, mas
`_AlphaParam` não é propriedade declarada do shader; no modo RenderTexture o Unity Android não define o uniforme → alfa 0 → RT
transparente → a RawImage mostra o fundo branco. Não era o RT 640x360 de 22/12 (branco também com o bundle original, w3) nem o glmemo (w10).
Os quadros chegavam à textura (UM_TRACE: 230 latches).
- w11: shader com alfa 1 trocado no blob (`scripts/patch-videoalpha.py`, APK de teste) → vídeo visível.
- **Correção adotada:** `ua_host` com `UA_VIDEO_ALPHA` (padrão ligado; `src/ua_host-videoalpha.py` no `glhooks.c`, `scripts/build-uahost.sh`,
  ua_host sha bb52e275…): no `glShaderSource`, fontes com `samplerExternalOES` ganham `SV_Target0.w = 1.0`. O cache
  `data/cache/UnityShaderCache` guarda o shader antigo: o launcher o apaga uma vez (marca `data/cache/.so-videoalpha1`). w14: vídeo ok.

**Ritmo do vídeo** (mesmo roteiro, quadros entregues no anime com `UM_TRACE=1`, ~14 s):
| decodificador | vídeo | quadros | |
|---|---|---|---|
| libvpx (software) | 1920x1080 | 18 em 13,2 s (~1,4/s) | w12 |
| libpmhwdec + Rockchip MPP (hardware) | 1920x1080 | 157 em 14,0 s (~11/s) | w9 |
| libpmhwdec | 640x360 | 301 em 14,1 s (~21/s), sem atraso | v1 |
| libvpx | 640x360 | 290 em 13,6 s (~21/s), sem atraso | v2 |
- libpmhwdec 858cb05 (Knifethrower, LGPL-2.1+) + MPP 1.1.0 (Apache-2.0) armhf: `scripts/build-pmhwdec.sh` + `copy-pmhwdec.sh` → `build/pmhwdec/`;
  autoteste no R36S: VP8/H.264/HEVC em rkmpp. `UM_PMHWDEC=pmhwdec/libpmhwdec.so.1` no port.env; o launcher do pmunity já abre e devolve
  `/dev/vpu_service`/`/dev/hevc_service` quando há `pmhwdec/`. No pacote (licenças + SOURCES.txt).
- **No console os dois vídeos estão em 640x360**, reencodados no PC a partir da cópia do usuário (ffmpeg do `imageio-ffmpeg`, VP8 crf 10, áudio copiado;
  originais em `/roms/so-video-orig`). **O pacote não pode levar isso** (dado do jogo); o passo `video` do pmunity só trata VideoClip em `.resource`.
  Próximo: reencodar no aparelho na instalação (ferramenta pequena com o encoder VP8 do pmu, `setup-rs/crates/video`, ou caminho equivalente).

**Carga inicial** (perfil p1, UA_PROF 25 s na carga): 46% em `LocalizationManager.Init` → `SplitCsvGrid` parte ~4 MB de CSV (13 arquivos, todos
os idiomas) com Regex interpretada, **duas vezes por linha**; mais `LocalizationColors.ApplyColorReplacement` (Regex `<color=` em todo texto).
- `src/somaps/SoLoc.cs` (no SoMaps.dll; patch `souldiers-perf`): analisador à mão que reproduz a Regex (inclusive o recuo entre aspas), uma vez
  por linha; `ApplyColorReplacement` devolve direto texto sem `<color=`. `SO_LOC=0` volta à Regex.
  Verificado (`scripts/verify-soloc`, .NET 8): 7.059 linhas reais e 3 milhões aleatórias, **0 diferenças**. CSV de teste em WSL `~/gk/so-csv` (não distribuir).
- Aviso de save aos **~106 s** (l2) contra 119–124 s antes (w1–w14); maior quadro 80 → 65 s. Textos e cores conferidos por captura (classe, status, inventário).
- `UA_GC_HEAP=128 MB` (g1): nada muda na carga, descartado.
- Por thread na fase (th1, 20 s, 80 °C, CPU 1008): UnityMain 95%, UnityGfxDeviceW 38%, mali 9%, Jobs ~5% cada, áudio < 5% (sem o problema
  do FMOD do Valfaris). Fase 18,6 fps, igual.

**GC incremental** (`gc-max-time-slice=3` no `boot.config`; o perfil t22 mostrava ~6% de custo próprio em barreiras de escrita): A/B com
`scripts/ab.sh` (mesmo save e roteiro; 78–80 °C, CPU 1008), APK `build/Souldiers-l2-nogcinc.apk` (`scripts/apk-bootconfig.py -gc-max-time-slice`).
| rodada | fps (6 últimas janelas) | perfil 10 s |
|---|---|---|
| gA incremental (1ª) | 19,8 | 20,2 |
| gB sem incremental (2ª) | 19,4 | 18,3 |
| gA2 incremental (3ª) | 18,2 | 18,1 |
No gB `GC_dirty_inner`/`AO_or` somem (~3,5% de CPU própria), mas a thread principal passa a esperar mais a gráfica (futex 25% contra 12–20%):
**sem ganho mensurável**; o ruído entre rodadas iguais é ~1,5 fps. Mantido o incremental (coletas em fatias). Repetir cada configuração 2x antes de concluir.

**No console agora:** `Souldiers.apk` = `build/Souldiers-l2.apk` (sha 887e3363…, t22 + SoLoc; t22 guardado em `Souldiers.apk.bak-20261223-t22`),
`ua_host` novo (antigo em `ua_host.bak-20261223`), `pmhwdec/`, `port.env` com UM_PMHWDEC (antes: `port.env.bak-20261223-prehw`), launcher com
a limpeza do cache (antes: `/roms/ports/Souldiers.sh.bak-20261223`), vídeos 640x360. Cache antigo em `/roms/so-shadercache-bak-20261223` (pode apagar).
**Pacote** `dist/souldiers.zip` sha 23b5ee50… (ua_host novo, pmhwdec, SoLoc); instalação do zero ainda não testada.
Falta o usuário ver o vídeo e a abertura na tela.

## Câmeras e animadores na fase (23/12/2026, sem ganho)

`SoPerf.cs` ganhou chaves de medição/teste (padrão desligado; original em `src/somaps/SoPerf.cs.before-census`): `SO_CENSUS=1`
(câmeras + Animators a cada 300 quadros), `SO_ACTORS=1` (CullUpdateTransforms → CullCompletely em todo Animator ativo; 2 = também AlwaysAnimate, só teto),
`SO_ACTGRAPH=1` (grafo do SimpleAnimation de inimigos/NPCs para quando invisível), `SO_CAMOFF=nomes`. Só o SoMaps.dll muda:
`scripts/somaps-swap.sh <apk> <saída>` (WSL). **No console:** `Souldiers.apk` = `build/Souldiers-c1.apk` (sha 35887ffa…, = l2 com as chaves desligadas);
l2 em `Souldiers.apk.bak-20261223-l2`.

c1 (`SO_CENSUS=1 UA_GL_TRACE=20`, `captures/so-c1`, ~19 fps):
- **Câmeras ligadas na fase:** `MainCamera/Camera` (Base, post, pilha [UICamera]) 8,3 ms de CPU por quadro; `UICamera` (overlay, HUD) 3,1 ms;
  `Eraser_Cam_Overlay_Plains1` (mapa) 8 vezes em 300 quadros. `OverlayFXCam`, GUICamera, mapas, Tips: desligadas. **Nenhuma câmera sobrando**;
  pôr o HUD na câmera principal levaria bloom ao HUD (muda a imagem).
- **GL por quadro:** 12 passes, ~88 draws, ~65 mil vértices (32 passes nos quadros de bloom). Principal em fb30 640x360: 48 draws (GPU 17 ms) + 24 draws,
  separados pela textura de luz fb6 192x108; post fb28/fb27; overlay UI = 2 passes vazios (clear de fb29 e da textura de luz fb6: UICamera usa o renderer 2D) + 10 draws + blit fb0.
- **Animators:** 194 ativos, só 10 visíveis; 178 CullUpdateTransforms, 16 AlwaysAnimate, **0 CullCompletely**; 179 com SimpleAnimation (23 grafos tocando).
  Grupos: foregrass 106, tree 46, pichiti 13, branch 6. Perfil gA: `DirectorManager::ExecuteStage` = 20% da UnityMain (~10 ms; `UpdateAvatars` 62% disso).
- Curioso: `beginFrameRendering` roda ~2x por quadro (a câmera principal aparece 150 vezes em 300 "quadros"); não investigado.

**A/B (série única b1 a1 g1 b2 a2 g2 u1, mesmo save e roteiro, 78–83 °C, CPU 1008):** fps = média das 5 últimas janelas de 10 s;
ms ocupados por quadro = % rodando ÷ fps do perfil de 10 s; animação = parte de `DirectorManager::ExecuteStage` nas amostras da UnityMain.
| config | fps | UnityMain ocupada | gráfica ocupada | animação |
|---|---|---|---|---|
| base (b1 / b2) | 20,9 / 19,0 | 42 / 42 ms | 33 / 35 ms | 19,7 / 17,3% |
| `SO_ACTORS=1` (a1 / a2) | 19,7 / 18,9 | 38 / 37 ms | 34 / 34 ms | 7,8 / 8,2% |
| + `SO_ACTGRAPH=1` (g1 / g2) | 19,6 / 17,8 | 39 / 38 ms | 35 / 35 ms | 9,5% / não medido |
| sem UICamera (u1, 1 rodada, sem HUD) | 19,2 | 40 ms | 31 ms | 17,5% |
- **Nenhum ganho de fps.** `SO_ACTORS` corta ~4 ms da thread principal, mas ela passa a esperar em `Semaphore::WaitForSignal`.
  A gráfica não muda (~34 ms ocupada) e fica ~35% bloqueada, 2/3 disso dentro do libmali (+0x290e49; o que ele espera não foi identificado); GPU em ~65%.
- Nem tirar o HUD inteiro muda o fps: o overlay não vale mais trabalho.
- **Decisão:** chaves seguem desligadas por padrão. Culling em inimigos pode congelar IA fora da tela (eventos de animação) e não foi testado em combate.
- Capturas iguais entre as configurações (`captures/ab-23dez.png`); imagem parada não prova que o cenário anima.

**Próximo:** a thread gráfica. Identificar a espera no libmali (GPU ou trabalho do driver?) com uma variável por vez, p. ex. resolução interna menor
só como teste: se o fps subir, é GPU (o 1.º bloco de 48 draws em fb30 custou 17 dos ~35 ms no trace com glFinish). `SO_ACTORS` só volta à mesa se a gráfica cair.

## Validação
| Item | Estado |
|---|---|
| Chega à fase, HUD, andar, atacar, rolar, inventário | por captura e controle injetado (t9 em diante) |
| Cores dos personagens | corretas por captura (t8); o usuário tinha visto o defeito antes da correção |
| Travadas por swap | swap do processo ~600 → ~320 MB (t7) |
| Som | **não testado** (volume 0) |
| Controle físico, gatilhos, Select+Start, saves entre sessões, abertura pelo ES | **não testados** |
| Instalação do zero com o pacote final | **não testada** |
| Painel vertical (RG52) | abre com imagem pequena no canto (usuário, 25/12); correção `UA_RENDER_SIZE` aguarda teste |

## Desempenho (mesmo ponto da fase, junto ao portal; CPU limitada a 1008 MHz pelo calor, ~83 °C)
| Teste | Mudança | fps |
|---|---|---|
| t14 | original | 14,5 |
| t13 | só as colunas visíveis das malhas, enfeites fora da tela parados, teclado só quando há tecla | 15,4 |
| t17 | + camadas com as mesmas luzes desenhadas juntas | 16,7 |
| t18 | + brilho com no máximo 3 níveis (chão um pouco mais escuro) | 17,9 |
| t19 | t17 + tabela de cores guardada, brilho original | 18,3 |
| **t22** | t19 + brilho em quadros alternados, eixos lidos 1x por quadro, `playmaker-delayedquiet`, `imgui-no-layout`, `unity-object-null` | **~18,5**, travadas a cada 10 s 160 → 95; imagem igual |

Configuração final = t22 (padrões do `SoPerf.cs`); é a que está no console (`Souldiers.apk` sha256 0110f2c7…).
`unity-object-null` só existe no APK de teste: no pacote fica de fora, porque a instalação aplicaria o ajuste ao CoreModule do PC.
Dormir os menus fechados (`SO_MENU`) não pegou nenhum menu no t22; não ajuda nem atrapalha.
**30 fps fora de alcance** neste aparelho: depois de tudo isso, a thread principal (URP gerenciado, animação 10 ms, Update 8 ms)
e a gráfica (driver Mali, trocas de alvo de desenho) ficam em ~50 ms por quadro cada uma.

t11, t12, t15 e t21 não valem para comparação: chão faltando, posições diferentes, personagem andando e APK de teste montado sem o caminho dos vídeos.
No t19 a thread principal fica 83% ocupada e a gráfica 78%: as duas precisam cair para chegar a 30 fps.

## Peças
| Item | Onde |
|---|---|
| Doador | `donors/donor-2019.4.32f1-mono-armv7.apk`, sha256 60e68e74... (`scripts/build-donor.ps1`) |
| Pacote sem dados do jogo | `dist/souldiers.zip` (`scripts/package.sh`, no WSL) |
| Conquistas da GOG desligadas | `src/hooks/post_convert.sh`: 3 métodos do `GOGManager` retornam na hora (senão exceção a cada quadro) |
| Vibração | `src/stubs/libXInputInterface.so` (do Tails of Iron), copiado por `src/hooks/post_install.sh` |
| 16:9 centralizado no painel 4:3 | `UA_ASPECT=16:9` |
| Personagens por paleta sem compressão ASTC | `src/exact-names.txt` (`scripts/make-exact.py`) |
| Mapas, malhas, animadores, camadas, brilho | `src/somaps/` (chaves `SO_*` no topo de `SoPerf.cs`); compila com `src/somaps/build.sh` |
| Malhas legíveis em execução | `src/meshes.json` (`scripts/make-meshes.py`) |
| Sons comprimidos na memória | `src/sounds.json` |
| Clocks | `src/port_clocks.py`, do port do Infernax (terceiros; creditar) |

## Testar
- `scripts/ab.sh <tag> "<VARS>" ...`: mesmo save (`/roms/so-save-ref`) e mesmo roteiro, para comparar.
- `scripts/make-test-apk.sh <saida.apk>` (WSL): APK com os DLLs novos como a instalação os faz, sem reconverter.
- `scripts/run-test.sh <s> <tag> "<capturas>" "<injeção>" "<VAR=val>"`: log e PNG em `captures/`.
- `scripts/r36s-setup.sh`: instalação no aparelho. Cópia do jogo em `/roms/souldiers-src/Souldiers_Data` (apagar no fim).

## Memória e travadas (22/12/2026, lições do Apotheon; R36S agora em <ip-do-console>)

Achado de 21/12 (outro agente, sem registro; vale conferir): `port.env` do console ganhou `UA_FRAME_LOCK=30` no R36S (espera por
relógio; a ~18 fps não faz nada). APK no console = `build/Souldiers-t22.apk` (sha c94881a7…); o "curvepatched" foi revertido.

Medição m1 (`scripts/mem-test.sh`, mesmo save; `captures/so-m1`):
- **GPU (Mali `gpu_memory`) ≈ 372–385 MB**, não paginável; o jogo fica com ~110–170 MB de anon residente e ~300–400 MB em zram.
- **Cada coleta completa custa 3–12 s** (heap 128 MB, 99 MB vivos, quase todo em zram). Coletas naturais caem no título→save→fase
  (11,7 s); no log de 21/12 (jogo real) também no meio do jogo (10,8 s, 12,1 s, 13,5 s).
- Heap vivo: `String` 537 mil / 39–42 MB; catálogo do Addressables (55 388 chaves, 55 395 `IResourceLocation[]`); localização com
  **todos os idiomas** (5 559 dicionários, CSV ~3 MB); PlayMaker `ActionData`/`FsmBool`…; `FsmLog` ligado no build (10 000 entradas; não pesa na CPU).
- 8 `LogError` por quadro (`_Curve*`; vinham do nosso `SoPerf`, corrigido em 24/12) não aparecem no perfil (< 0,8%): só enchem o log.

**m2 = RTs dos 17 mapas sem depth + RT do vídeo de abertura 1920x1080 → 640x360** (`src/rendertex.json`, `scripts/patch-rt.py`):
| | m1 | m2 |
|---|---|---|
| GPU chegada / fim | 95 119 / 98 609 páginas | 87 581 / 87 696 (**−29 / −43 MB**) |
| MemAvailable na fase | ~115 MB | ~135 MB |
| coleta forçada 1 / 2 | 8 616 / 3 151 ms | 2 694 / 2 601 ms (uma amostra cada) |
| fps na fase | ~17,7 | ~17,8 |
Sem erro novo no log; jogo e menus normais por captura (`so-m2v`). **Tela de mapa não validada**: o save de referência ainda não tem mapa.
No console: os 18 bundles novos instalados; originais em `/roms/so-rt-orig` (voltar = copiar de volta para `Game_Data/StreamingAssets/aa/StandaloneWindows64`).
Pacote `dist/souldiers.zip` regenerado com o passo `rendertex` (sha 5e609ba7…); instalação do zero não testada.

Próximos candidatos, em ordem: `CamOverlayRT` 1920x1080 + depth 24 (16 MB quando um efeito de câmera toca) → 640x360; atlas de partículas
8192² (28,5 MB, 55% ocupado) pela metade, com conferência visual; coleta nas transições (`UA_GC_TIGHT`, sem flag de carga pronta:
`SceneTransitionManager` não tem um bool "carregando" limpo e as salas vizinhas carregam durante o jogo); idiomas não usados fora do heap (~6 MB).

## Ideias para a volta (22/12/2026)

Lições do port do Apotheon (terceiros) em `D:/Projetos/claude/port-knowledge/entries/apotheon-lessons-checklist.md`.
Ordem para este jogo:
1. ~~Auditoria do que fica preso na RAM~~ feita em 22/12 (acima): bundles LZ4HC (lidos por blocos), sons já comprimidos; o peso preso é a GPU.
2. Medir engasgos (máximo e quadros acima de 100/200 ms, 2 passagens) na área que caía para 17–20 fps.
3. GC/trim só na transição; `maximumDeltaTime`; espaçar timers de IA.
