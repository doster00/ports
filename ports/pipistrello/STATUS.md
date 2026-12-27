# Pipistrello and the Cursed Yoyo — Switch no RG43H

## Estado em 13/12/2026

Estrutura de desenvolvimento criada pelo template do hub. Alvo inicial: RG43H Pro com dArkOS, RK3562, Mali-G52, 2 GB e tela 1024×768, conforme DEVICES.md.

A demo Steam foi identificada anteriormente como Unity 2022.3.44f1 IL2CPP x86-64. A versão do motor, a API gráfica, o build-id e os serviços do Horizon da edição Switch seguem pendentes de confirmação. Backend em avaliação: NSO AArch64 com host Linux ARM64. Se a triagem indicar NVN, avaliar DroidPlay/Vulkan a partir de Chained Echoes e Infernax. Para OpenGL/EGL da NVIDIA, avaliar NextOS/GLES. Conferir o RomFS antes de escolher.

Dois arquivos locais com extensão NSP e ID no nome `0100D1E01FB56800` falharam na validação PFS0. Detalhes em [registro de triagem](experiments/2026-12-13-triagem-switch.md). Build, pacote PortMaster e teste de imagem, som, controles e saves no RG43H estão pendentes.

A edição Nintendo Switch original é a base pretendida. [Página oficial da Nintendo](https://www.nintendo.com/en-ca/store/products/pipistrello-and-the-cursed-yoyo-switch/).

## Retomar

Coloque o ExeFS e o RomFS já extraídos da mesma versão da sua cópia em `gamedata/exefs/` e `gamedata/romfs/`. A partir da raiz deste projeto:

```powershell
python D:/Projetos/claude/tools/switch/swpkg.py exefs gamedata/exefs --json
python D:/Projetos/claude/tools/switch/swpkg.py nso gamedata/exefs/main --imports --json
Get-ChildItem gamedata/romfs -Name
```

Registre build-id, tamanhos de segmentos e BSS, serviços e módulos gráficos. Confira os imports de cada `subsdk*` e o conteúdo do RomFS para identificar o renderizador ativo antes de adaptar um host. O primeiro teste no alvo deve buscar um quadro registrado por captura KMS, com medição de RAM.

## 13/12/2026 (tarde) — continuação do handoff do Muse (Claude)

Handoff do Muse em `muse-handoff/pipistrello/` (zip SHA-256 fb15505f…, original em Downloads). Build local:
`muse-handoff/pipistrello/build/build-local.py` (Zig 0.14 do WSL + framework/sysinc do `ports/unmetal`).
Teste automatizado: `scripts/forcetest.sh <tag> <none|red|uv|texN> <hashes> <s>` (regenera catálogo, compila, envia,
roda com `run-test.sh`, volume 0 antes/depois, baixa capturas e converte para PNG). Console: `ark@<ip-do-console>`
(Tailscale 100.71.52.10 não respondeu). Binário do Muse guardado no console como `bin/pipistrello-nx.muse`.

Causa da tela preta (bisseção por força seletiva: blit final ok → uber ok → entradas do uber com conteúdo):
1. **FMNMX invertido no tradutor**: Maxwell é `pred ? min : max` (yuzu `Select(pred,min,max)`); o tradutor fazia o
   contrário → `min(abs(c),1e-7)` e `min(0,c)` no sRGB do uber (preto) e `max(x,65504)` no bloom (branco).
2. **FMUL32I** lia Rd como fonte; o correto é `Rd = Ra * imm32` (quebrava o pow 1/2,4).
3. Sampler separado: Unity liga textura no slot t e sampler no slot s≠t; host agora monta o handle com textura de t
   + sampler de s (`momo_unit_handle`, offset do catálogo com `(s+1)<<16`). Efeito visual isolado não medido.

Resultado (f2, 100 s, BC_DIAG ligado): **imagem real por captura** — abertura "Pocket Trap Game System"
(`captures/marcos/2026-12-13-f2-abertura.png`). Fundo oliva (72,74,8) e cores esverdeadas a conferir. ~4–5 quadros/s
com diagnóstico, RSS pico 1,17 GB.
4. **HSETP2** gravava um só predicado `(lo||hi)` e o segundo como negação; o certo (yuzu) é P=lane baixa, Q=lane alta
   (H_AND: P=and, Q=!P). Afeta a paleta de 4 tons do frag 24.
5. **Desvios ignorados**: o tradutor descartava BRA/PBK/BRK/SSY/SYNC e executava todos os ramos em sequência. Só o
   frag 24 (sprites/paleta, `89d46ea3`) tem desvio real. Agora `switch(pc)` dentro de laço, PBK/SSY por pilha estática,
   alvo em palavra de escalonamento = instrução seguinte.

Resultado c1 (150 s, BC_DIAG=0): **tela de carregamento correta** (fundo com padrão, console 3D, "3%"→"18%";
`captures/marcos/2026-12-13-c1-carregando.png`). Carregamento lento (o Unity integra assets por quadro; ~5 qps).
Teste g2 anterior (com o shader errado) morreu por `T2_MEMORY_FLOOR` com RSS 1,76 GB durante o carregamento.
Entrada: injeção chega (`HID_SAMPLE`); BTN_SOUTH = B do Switch, BTN_EAST = A.
6. **TLS** offset 0x15ee0 > imediato do LDR → toda leitura de TLS virava trap (32 M traps em 8 min). Portada a correção
   do Battle Chasers (`tls_stubs.h`: ADD #imm,LSL#12 + LDR). Original: `native-pipi/tls_stubs.h.before-large-offset`.
7. **Memória**: sem o piso fixo (`T2_MEMORY_FLOOR_MIB=0`) a zram de 1,5 GB absorve o pico do carregamento; RSS estabiliza
   ~1,65 GB e a guarda ciente de swap continua ativa. Falta levar isso ao launcher.

Resultado K1 (1000 s, TLS corrigido, piso 0): **tela de título correta** (`captures/marcos/2026-12-13-K1-titulo.png`),
~9,4 q/s médios (antes ~5), sem queda. Coletados 2 shaders novos → catálogo 34/34 traduzidos.
Pendente: entrar no jogo (K2 com injeção), material 3D do console da abertura com reflexo azul/verde estranho
(suspeitas: cube como 2D, R16/float aproximados, shaders 2/4/5/29), desempenho, som, controles, saves, launcher.

K2 (650 s, injeção A/START no título): **New Game → cena de história correta** com texto legível
(`captures/marcos/2026-12-13-K2-historia.png`); ~13 q/s médios; nenhum shader novo. Launcher do console: piso de memória 0
(backup `pipistrello/Pipistrello.sh.muse`), binário `1f40602d…` (catálogo 34), `exitwatch.py` copiado da base.
Falta: usuário testar pelo menu (imagem, controle, som, Select+Start), material 3D da abertura, FPS em jogo, saves,
merge do update v262144, empacotar sem dados.

## 13/12/2026 (noite) — material 3D do console corrigido

8. **Cube map tratado como 2D**: TEX tipo 3 saía `texture(sampler2D, vec2)`; o host liga o probe em
   `GL_TEXTURE_CUBE_MAP`, então o `sampler2D` lia a 2D velha da unidade (reflexo azul/verde). Tradutor agora emite
   `samplerCube` + `vec3` (frags 2/4/29/33). Host: `nvn_texture_parameters` e LOD/aniso ES3 aplicados no alvo cube.
9. **LOD de TEX bindless** vinha de `ra+3`; o certo (yuzu) é `rb+1` → agora `textureLod(..., rugosidade*6)`.
   Backups: `translator.py.before-cube`, `gen_catalog.py.before-cube`, `out.before-cube/`,
   `native-pipi/{nvn_texture_parameters,nvn_render}.h.before-cube`.
Resultado cube2 (150 s): console preto brilhante com reflexo sutil, sem manchas
(`captures/marcos/2026-12-13-cube2-console3d.png`). Bisseção texN dispensada (causa achada lendo o GLSL).

K3 (900 s, BC_DIAG=0): história avança; ~25,6 q/s na cena de história (quadros 6300→9900 em 141 s, por mtime
das capturas); RSS pico 1,81 GB. **Parou aos ~594 s com `ZERO_SHADER_NOT_PINNED`** (shader novo na cena seguinte).
Som: AUDOUT ~48 k quadros/s, 0 underrun, amostras não-nulas crescendo na história (falta ouvir). Saves: pasta vazia
(ainda não chegou a ponto de salvar).
- Shaders novos importados: vertex (K5, `5207-0`) e frag `5f627050` (K6, `8731-0`) → catálogo 36. K7 rodou 1050 s sem parar,
  mas a navegação por tempo caiu em Settings>Audio (meus "left" zeraram o Main Volume do jogo, não gravado: `saves/` vazio).
  `scripts/k-run.sh <tag> [s]` = rodada padrão (agora só A para navegar no título).
- K8 morto por OOM: **outro agente abriu `Bo - Path of the Teal Lotus` (ua_host) no mesmo RG43H durante o teste**.
  Não matei o processo; K9 espera o console ficar livre. Testes simultâneos no mesmo console invalidam RAM/FPS.

## 13/12/2026 (fim da tarde) — jogabilidade alcançada; FPS limitado por shader de sprite

- Shader `e148534f` exigiu no tradutor **FSET** completo (família 0x58x/0x48x, BF bit 52), **FCMP** (0x5ba/0x4ba/0x53a) e
  **SHFL** (aprox. própria lane); `gen_catalog.py` emite constantes cb1 NaN/inf como `uintBitsToFloat(bits)`.
  Backups `translator.py.before-fset`, `gen_catalog.py.before-nan`. Catálogo 37/37.
- **Navegação por tempo não é confiável** (título em tempos diferentes; caiu em Créditos/Settings). Agora:
  `scripts/live.sh start|shot|press|state` — jogo em segundo plano (setsid), captura KMS (`kmsgrab`, 1024x768) e
  toque por toque. O processo do jogo é `terminator2d-ne`. Não use `pgrep -f run-test` (casa com a linha do SSH).
- L3 (captura KMS): título → New Game → File 1 → história inteira → **jogo controlável** (jardim, HUD, START abre a pausa)
  `captures/live/L3-s6.png`, `L3-p1.png`. **Save gravado**: `saves/savefile1` (1093 B, 16:31).
- **FPS em jogo: ~5,2 q/s** (andando, 82 °C, GPU limitada a 400–600 MHz pelo térmico). Swap ~80–115 ms por quadro = GPU.
  Modo dock não: o host já responde portátil; Unity usa 1278x720 (Pixel Scale ×4,5 × 284x160) + janela 1920x1080.
  Teste de sensibilidade: Pixel Scale ×3,75 (1065x600, 0,69× pixels) → 4,8 q/s = **não é fill rate**.
  Os 3 programas quentes usam os frags com `switch(pc)` em laço (89d4 sprites, 5f62, e148).
- Correção: desvios só para frente viram código em linha reta guardado por `tgt_` (sem laço/switch); backup
  `translator.py.before-linear`. Binário `ef658a6c…` em teste (L4). Pixel Scale do save ficou ×3,75 (voltar a ×4,5).
- L4 (`ef658a6c…`, desvios em linha reta): título no console 3D correto (reflexo de vidro ok, `captures/live/L4-t.png`);
  **save reabre** após reiniciar (File 1: $15, 0:01:47 → cena do táxi). Data do save = 1970-01-01 (host devolve relógio 0).
  FPS em jogo **8 q/s** (era 5,2) com GPU ainda a 400 MHz.
- `BC_DIAG=0` ligava o diagnóstico (`getenv` sem comparar "0") → corrigido em 7 headers (`*.before-diag0`).
  Log de SVC/IPC agora limitado por id (16 primeiros + potências de 2) em `loader.c`/`ipc.h` (`*.before-svclog`).
- L5 (`232e68f4…`): 8,1 q/s, GPU 300 MHz (cooling 7, 83 °C), CPU 227 % espalhada nas threads do jogo.
- L6 (`852eb0f3…`, arrays r[]/p[] → variáveis; glslangValidator 37/37 ok): 8,3 q/s, sem ganho (fica, sem prejuízo).
- **Gargalo atual = térmico do RG43H**: GPU presa em 300–400 MHz de 1 GHz a ~82 °C. Pixel Scale ×3,75 do teste não
  persistiu (só existe `savefile1`; conferir se o jogo grava as configurações). Pippit aparece como silhueta azul na
  cena do táxi (provável realce de diálogo; conferir com o usuário).
- Instalado no console: `bin/pipistrello-nx` = `852eb0f3…`. ES ativo, volume 0, `saves/savefile1` mantido.

Próximo: (1) medir com o console frio e por passe de GPU (timer query ou desligar passes) para achar o passe pesado;
(2) limitar FPS/threads para reduzir calor; (3) relógio do host (data do save); (4) configurações persistem?;
(5) usuário testar pelo menu (imagem, som, controle, Select+Start); (6) launcher + pacote sem dados.

## 14/12/2026 — material do console 3D (tela de carregamento) corrigido no host

usuário apontou que o console da tela de carregamento ainda estava errado. Captura P1 (`captures/live/P1-t.png`): a
traseira girada parecia cromo azul com faixas brancas. O "corrigido" de 13/12 só tinha olhado a frente.
- Diagnóstico `pbrdbg` (novo modo de força no `gen_catalog.py`, backup `gen_catalog.py.before-pbrdbg`; D1, `captures/D1/`):
  albedo azul pintado na traseira, frente lisa (suavidade 1), laterais ásperas (LOD 6), probe preto nessa cena.
- 10. **Probe BC6H (id 161, 1024², 11 níveis) virava RGBA32F** → sem `GL_OES_texture_float_linear` o host caía em
  `NEAREST` sem mip (`PIPI_FLOAT_LINEAR_NEAREST`). Agora RGB9_E5 (filtrável, 4 B/px; ~100 MB a menos de GPU).
  `nvn_textures.h`/`nvn_render.h` (`*.before-e5`), campo `pipi_cube_e5`, log `ZERO_CUBE_REAL … rgb9e5=1`.
- 11. **R16_UNORM (id 59, LUT NHxRoughness 256x64)** tinha o byte baixo em R (ruído ×16 no especular). Agora R = valor
  normalizado. `nvn_texture_formats.h` (`*.before-r16`); `PIPI_R16_HI=0` volta ao antigo.
- E1 (`cdf16867…`, 170 s): console fosco e coerente nos dois lados (`captures/E1/folha.png`, `nvn-frame-ppm-6919-1740.png`);
  nenhum `PIPI_FLOAT_LINEAR_NEAREST`. RSS pico 1,83 GB (igual). **Falta o usuário confirmar** e ver se cena de jogo mudou.
- Instalado no console: `bin/pipistrello-nx` = `cdf16867…` (catálogo normal). Anterior `852eb0f3` em scratchpad local.

Desempenho (P1, interrompido no carregamento, `ZERO_DRAW_FINISH_PROFILE=1`, console frio 47→63 °C): no carregamento o
draw mais caro é o uber 1280x720 (~4,4 ms) + cadeia de bloom (alvos 640x360…20x11, ~0,6 ms cada) + blit 1920x1080 (~1,6 ms).
Em jogo (L6) são só ~38 draws/quadro: frag 26 ×9, 35 ×6, 20 ×22 a 1278x720 e o blit final a 1920x1080; replay ~30 ms de
CPU **em série** com swap ~70–86 ms (GPU). Política térmica `power_allocator`, 685 mW, disparo passivo 75 °C.
`scripts/live.sh` aceita `LIVE_ENV="…"` e grava `reports/therm-<tag>.log` (temperatura, GPU, CPU a cada 2 s).

Próximo: (1) usuário ver o console no carregamento; (2) perfil por draw **em jogo** com console frio
(`LIVE_ENV="ZERO_DRAW_FINISH_PROFILE=1" live.sh start P2`, título → A → File 1); (3) janela 1920x1080 → tamanho da tela
(blit final), sobrepor replay e GPU; (4) relógio do save; (5) launcher + pacote.

## 14/12/2026 (tarde) — console 3D: a causa principal era a tabela de formatos de vértice

usuário: "o console ainda tá com a textura errada" (binário `cdf16867`). Capturas E1 de fato mostravam frente preta e
laterais azuis listradas.
- T1 (`MOMO_TEXTURE_STATS=1 MOMO_TEXTURE_THUMB=512`, miniatura agora configurável, `momo_texture_stats.h.before-thumbsize`):
  as texturas do console são **ASTC 4x4 (0x79) 2048²**, ilegíveis por FBO.
- T3/T4 (`PIPI_ASTC_DUMP=1`, novo em `nvn_textures.h`/`nvn_replay.h`, `*.before-astcdump`): blocos lineares em
  `/tmp/astc-<id>-L<n>-….bin`; decodificados no PC (`texture2ddecoder`) saem **íntegros** (`captures/T3astc/folha.png`:
  96 = corpo azul/botões cinza, 157 = frente com logo, normais 64/92/140). Textura com 1 nível só (sem mip).
- U1 (força `pbruv` no `gen_catalog.py`): **UV fora de [0,1] e saltos entre triângulos** (`captures/U1/folha.png`).
- **12. Causa:** `native-pipi/nvn_vertex_format.h` tinha entradas com enum deslocado — `0x11` RG16F lido como RG8_SNORM,
  `0x29` RGBA16F como RGBA8_SNORM (+ 0x0e/0x1a/0x1b/0x08/0x09). Corrigido pelo enum oficial NVNformat, half = 0x140B;
  log `PIPI_VERTEX_FORMAT_SEEN` (no jogo: 0x22, 0x2e, 0x16, 0x29, 0x11, 0x25). Backup `nvn_vertex_format.h.before-nvnenum`.
- V1 (`765d0975…`, catálogo normal): console **azul com botões cinza, letras e logo**, dos dois lados
  (`captures/V1/folha.png`). V2 ao vivo (KMS, `captures/live/V2-*.png`): carregamento ok, título ok, A → cena do táxi
  com **Pippit colorido** (antes silhueta azul). Térmico 82 °C, GPU 300 MHz durante o carregamento.
- Observação: corridas T1/U1/V1 pelo `run-test.sh` com `T2_MEMORY_FLOOR_MIB=48` pararam em `T2_MEMORY_FLOOR` ~quadro 720
  (com dumps em /tmp ocupando RAM); `live.sh` usa floor 0 e foi até o jogo. Rever o floor no launcher.
- Instalado: `bin/pipistrello-nx` = `765d0975…`. ES ativo, volume 0. **Falta o usuário confirmar** no aparelho.

Próximo: (1) usuário ver o console no carregamento e no título; (2) perfil por draw em jogo com console frio (P2);
(3) blit final 1920x1080 → tela, sobrepor replay e GPU; (4) relógio do save; (5) launcher + pacote.


## 14/12/2026 (noite) — otimização: modo dock com resolução menor + acordar dirigido das threads

- **Modo dock com resolução reduzida** (`native-pipi/pipi_dock_res.h`, novo; backups `loader.c`/`ipc.h` `.before-dock`).
  A função de resolução do Unity (`main.text+0x78ce04`) parte de 1280x720 e troca para 1920x1080 fixo quando
  GetOperationMode/GetPerformanceMode == 1 (tabela por modo em `[obj+0x1c]`). `PIPI_DOCK=1` faz ICommonStateGetter 5/6
  e APM responderem 1 e troca os 4 MOVZ do ramo dock (`0x78ceb8/bc`, `0x78ced0/d8`) por `PIPI_DOCK_W/H` (padrão 960x540),
  conferindo os bytes originais (`PIPI_DOCK_RES_MISMATCH` se divergir). Mesma lição do Minishoot.
  Conferido no log da W1: alvos de cena 923x520/960x540 (antes 1278x720), viewport final e `nvnWindowSetCrop` 960x540.
  Os 3 buffers da janela seguem alocados em 1920x1080, mas o jogo só desenha no recorte.
- W1 (960x540, `4346b616`): jardim 7,7–9,9 q/s; W2b (640x360): 8,4 q/s; swap caiu (44–56 → 17–28 ms) mas o replay
  subiu para 47–96 ms → **resolução não era o gargalo em jogo**.
- **Causa achada (perf, W2b):** 48% do CPU do processo no kernel (futex/escalonamento), ~81 mil trocas de contexto/s,
  ~15 threads com ~4.400 acordadas/s cada. Todas as esperas do guest (mutex, condvar/key, arbiter, WaitSynchronization)
  dormiam no condvar global `kernel_changed`, e **o fim de cada SVC/IPC** (`loader.c`, despacho do SIGTRAP) fazia
  `pthread_cond_broadcast(&kernel_changed)` → manada a cada chamada de sistema.
- **Correção** (`threading.h`, `zero_address_arbiter.h` + todos os `pthread_cond_broadcast(&kernel_changed)` → `kernel_broadcast()`;
  backups `*.before-wake` em 11 arquivos): condvar por thread do guest; `mutex_release`, `key_signal` e
  `zero_address_signal` acordam só o alvo; `kernel_broadcast` = broadcast antigo (esperas do host) + acorda só quem
  está em WaitSynchronization. `PIPI_THREAD_WAKE=0` volta ao global.
- W3 (`9666514e`, 640x360, GPU presa em 300–500 MHz a 82 °C): carregamento muito mais rápido (quadro 727 em 60 s; antes
  ~880 em ~4 min), abertura 22,5 q/s, táxi 20,4 q/s, **jardim andando 14,75 q/s (W2b: 8,4 → +75%)**; trocas de contexto
  ~55 mil/s, CPU de sistema 37% → 16%. Imagem certa por captura (`captures/live/W3-*.png`), save carrega, sem STOP.
- Instalado no RG43H: `bin/pipistrello-nx` = `9666514e` (anterior `765d0975` = `bin/pipistrello-nx.before-dock`).
  `port.env`: `PIPI_DOCK=1 PIPI_DOCK_W=640 PIPI_DOCK_H=360` (original `port.env.before-dock`). ES ativo.
- `scripts/live.sh fps [s]` mede quadros apresentados/s + temperatura e GPU. Injeção: `b` = A do Switch, `a` = B.

Próximo: (1) usuário jogar pelo menu (fluidez, imagem 640x360, controle); (2) manada restante (~55 mil trocas/s):
eventos sinalizados acordam todos em WaitSynchronization a cada SVC → acordar só quem espera aquele handle;
(3) `perf` do replay (~25 ms/quadro: `nvn_render_resources` no topo); (4) comparar 640x360 x 960x540 agora que o CPU
caiu; (5) teto de clock CPU/GPU para fugir do térmico (port_clocks); (6) relógio do save; (7) launcher + pacote.

## 14/12/2026 (noite 2) — acordar por handle, 16:9, cores do jardim

- **Acordar por handle** (`threading.h`, backup `threading.h.before-handlewake`): WaitSynchronization registra os handles;
  `kernel_broadcast` só acorda quem tem algum pronto (evento, thread terminada, cancel, handle inválido). Log
  `PIPI_WAKE broadcasts/sent/skipped` (99,4% pulados). Reversão `PIPI_HANDLE_WAKE=0`. Binário **`97cda914`** instalado
  (anterior `9666514e` = `bin/pipistrello-nx.before-handlewake`).
- A/B no mesmo binário, jardim parado, 81–83 °C, GPU 300 MHz (`reports/garden-AB.txt`, `scripts/garden-run.sh`):
  sem filtro 15,2/16,0 q/s, 88 mil trocas/s, sistema 50%; **com filtro 20,2/20,1 q/s, 33,6 mil trocas/s, sistema 23%**.
  H1 andando 19,45 q/s (W3: 14,75). Carregamento mais rápido.
- `live.sh fps` agora mostra `cs/s` (trocas de contexto do sistema) e `cpu_usr_sys%` (do processo, % de um núcleo);
  backup `live.sh.before-ctxt`.
- **16:9** (pedido do usuário): `NEXTOSSETTINGS.txt` com `video.aspect=preserve` + `export T2_SETTINGS_PATH=…` no `port.env`
  do console (backup `port.env.before-169`). Log: `effective=preserve content=0,96,1024,576 distorted=0`; captura
  `captures/live/S1-g.png` certa. Antes era `stretch` (16:9 esticado em 4:3). Levar ao launcher/pacote.
- **Cores do mundo variam** (usuário: "as cores mudam à medida que ando"): mesmo ponto do jardim sai verde (B1, A2, S1),
  verde escuro (B2), ciano (A1, H2) ou com vermelhos azulados (H3); HUD sempre certo. **Ocorre com e sem o filtro (A1)
  → não é a mudança de hoje.** Hipóteses: luz 2D do URP (formato HDR da textura de luz com canais trocados, uniforms por
  luz, mistura aditiva/limpeza com `COTM_FBO_REBIND_SKIP`), ou ciclo dia/noite legítimo do jogo (não confirmado).
- Tela interna do console 3D no título segue escura (já era assim na W3).

Próximo: (1) usuário dizer se o jogo tem dia/noite/luz animada (ou foto do jogo original no jardim); (2) se for bug: desligar
um cache por vez (`COTM_FBO_REBIND_SKIP=0`, `COTM_UNIFORM_PROGRAM_CACHE=0`, `COTM_TEXTURE_PARAMETER_CACHE=0`) e listar
formatos das texturas de luz (R11G11B10F/RGBA16F); (3) `perf` do replay (ainda não feito); (4) 640x360 × 960x540 com o
CPU novo; (5) port_clocks; (6) relógio do save; (7) launcher + pacote (16:9 incluso).

## 14/12/2026 — verificação inicial das cores no jardim

- RG43H confirmado livre e IP `<ip-do-console>` confirmado pelo usuário. Versão instalada não foi alterada.
- Runner temporário de diagnóstico: `scripts/run-test-cache.sh` (SHA-256 `7dc662d0fd8649b2205748542852856e0c176c5045da91950f95b6ca9fb5f12d`), piso de memória 0; não substitui `run-test.sh`.
- Primeira corrida com piso 48 MiB encerrou no carregamento: `STOP status=T2_MEMORY_FLOOR`, RSS pico 1.797.456 KiB; não produziu comparação visual.
- Corrida FBO isolada (`COTM_FBO_REBIND_SKIP=0`, os outros dois caches em 1) chegou ao jardim. Captura KMS: `captures/live/C-FBO-g.png`; quadro verde normal, HUD presente. A captura única não determina se a variação foi corrigida.
- O encerramento da corrida FBO deixou o ES ativo. Uma tentativa posterior de mudar de corrida teve erro de quoting no comando local e o SSH passou a falhar em `banner exchange`; estado/processos finais do console não foram confirmados. Nenhuma nova conexão ou comando será tentado nesta fase.
- Testes de `COTM_UNIFORM_PROGRAM_CACHE=0` e `COTM_TEXTURE_PARAMETER_CACHE=0` **não concluídos**. Não atribuir a causa às caches. Antes de retomar, confirmar console livre e acesso SSH; conferir ES, processo, volume (deixar 30% com ES ativo), swap/RAM e integridade do save.
- O helper temporário deve ser removido ao recuperar acesso. O erro de memória do primeiro ensaio decorreu do piso 48 do runner; para novos ensaios usar piso 0 e só uma corrida por vez, encerrada e verificada antes da seguinte.

Próximo: recuperar/verificar acesso ao RG43H e estado do ES; depois repetir os dois caches restantes isoladamente, capturando a mesma posição do jardim. Ainda é preciso comparar imagem em movimento para separar bug de cache de iluminação/ciclo legítimo.
