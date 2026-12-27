# Project state

- Updated on: 25/12/2026 03:10 (v25 instalado: queda do `_CIpow` corrigida e corte de coisas pequenas; v20 a v25 sem commit)
- Goal and completion criterion: Psychonauts (2005) jogável no R36S (1 GB, Mali-G31 GLES 3.2) pelo menu, com imagem
  confirmada pelo usuário; rota nativa (recomp estática do exe de PC), **não** a rota Switch/NVN (pedido do usuário).
- Project / branch / commit: base = `upstream/Psychonauts-nx` (Ligux01, MIT, release 0.5.9, commit 09bbc21).
- Physical device, revision and firmware: R36S (dArkOS Debian 13, libmali-bifrost-g31 gbm), ver DEVICES.md.
- Backend, executed binary and SHA256/build-id: jogo Steam app 3830, build 5757472, `Psychonauts.exe`
  sha256 `cec69da17e9a5a385f88b8667f9370bf25198a12604a4c251459f68ca077a7e3` (md5 dd54e65c…) = hash aceito pelo
  pipeline do Psychonauts-nx (achado em `manifests/functions/crt_*.json`). Dados em
  `C:/Program Files (x86)/Steam/steamapps/common/Psychonauts` (nunca copiar para o pacote).

## Veredito da análise (21/12/2026)

Psychonauts-nx **não é dump de Switch**: traduz cada função do `Psychonauts.exe` (x86-32 Windows) para C uma vez
(xboxrecomp do SH2-NX), compila para aarch64 e responde Windows/CRT/D3D9/DirectInput/som com código nativo. No Switch
usa EGL + Mesa OpenGL (não NVN). É a mesma família do Torchlight 1 (recomp + renderizador próprio) → **rota escolhida**.

Trocar só a camada de plataforma:
- `runtime/switch/switch_main.c` (libnx) → `linux_main.c` (SDL2 KMSDRM, mmap da janela de 4 GiB do convidado).
- `runtime/d3d9/` (~5,3 mil linhas, já tem `d3d9_platform_sdl.c`) de GL 4.3 core → GLES 3.2. Pontos a portar:
  `#version 430 core/450` → `310 es`/`320 es` (precisão; `layout(binding)` ok em 3.1+); `glClipControl` (não existe
  em GLES → remapear y/z no shader); `glGetTexImage`/`glGetCompressedTexImage`/`glGetBufferSubData` (leitura de volta →
  cópia na CPU, FBO+glReadPixels ou glMapBufferRange); `GL_BGRA` (troca na carga); **DXT1/3/5 sem S3TC no Mali-G31**
  → descompressão na CPU para RGBA8/RGB565 ou transcodificação para ETC2 (cuidar da RAM).
- Vídeo Bink via ffmpeg (`runtime/video/bink_video_ffmpeg.c`); som a conferir (OpenAL/ISACT do jogo).

Riscos (estimados, não testados):
- CPU: no Switch (A57 1,02 GHz) a thread do jogo leva 25–36 ms (camp 36–40 fps, picos 25–28), limite é CPU
  (`docs/SPEED_PLAN.md`). A35 a 1,3 GHz ≈ 0,6–0,7× disso → estimativa **~18–25 fps** no R36S, picos piores.
  O PGO da release só vale para build na pasta original.
- GPU: G31 a 400 MHz, 640x480; usar o preset "performance" do Switch (sem sombras/efeitos) como padrão.
- RAM: 895 MB livres no R36S; consumo do convidado ainda não medido (requisito PC: 512 MB).
- Licença: código do SH2-NX lido no build não tem licença declarada (THIRD_PARTY.md) → conferir antes de distribuir.

## Plano em fases
1. Build de referência **x86-64 Linux no WSL** (desktop GL; ver `docs/DEVELOPERS.md`) até o título no WSLg.
   Prova de que o pipeline aceita a cópia e dá referência de imagem.
2. Build **aarch64 Linux** (sysroot trixie, como Torchlight 1), ainda GL desktop, rodando até o primeiro stop.
3. `d3d9` em GLES 3.2 + DXT na CPU; testar primeiro no WSL com GLES (Mesa) e depois no R36S.
4. Plataforma KMSDRM, lançador (fecha/religa ES), controle, som, saves; medir fps/RAM.

## Andamento 21–22/12/2026 (agentes)
- Fase 3 (GLES) feita no ramo `gles` (worktree `upstream/wt-gles`): `-DPSYCH_GLES=1`, `#version 310 es`, y/z no VS
  no lugar de glClipControl, DXT→RGBA8 na CPU (`PSYCH_DXT_FMT=16` = 16 bits), sem cópia-sombra. Validado só no
  Mesa llvmpipe (quadros iguais byte a byte ao desktop). Detalhe: `experiments/2026-12-21-fase3-gles.md`.
- Fase 4 (plataforma Linux) feita no ramo `linux-platform` (worktree `upstream/wt-linux`): `runtime/linux/`,
  alvo `linux-arm64` (clang + sysroot `~/work/sysroot-trixie-arm64-psy`), `tools/linux/build_game.py`,
  lançador `package/Psychonauts.sh` (só `bash -n`). Detalhe: `experiments/2026-12-21-fase4-linux.md`.
- Integração: `gles` mesclado em `linux-platform` sem conflito (f6c23fc) + PSYCH_GLES no alvo (5a60097);
  `build_runtime_check.sh` compila e linka (aarch64, glibc máx 2.38). Falta o código traduzido (fase 1, agente A).
- R36S: <ip-do-console> responde mas chave de host nova + login padrão recusado + porta 80 aberta → aguardando o usuário
  confirmar IP/senha (`experiments/2026-12-21-r36s-levantamento.md`).

- Fases 1–2 (agente A): tradução completa (10.373 funções, 0 falhas, 947 s) no clone LF `~/work/psychonauts-nx` (WSL);
  x86-64 desktop chega a "Create a Profile" (300 s sem stop) e aarch64 GL sob qemu chega à abertura — **imagem vista
  por captura** em `captures/fase2/`. Scripts em `scripts/`, detalhe em `experiments/2026-12-21-fase1-2-build.md`.
- Fase 5 (22/12): binário linux-arm64 completo GLES+KMSDRM+som `package/psychonauts/psychonauts.aarch64`
  (sha256 6a0e4c03…441975, GLIBC ≤ 2.38). Sob qemu + Mesa ES 3.2: 514 shaders/101 programas sem falha, Bink ok,
  título → perfil salvo → 1.º tutorial ("look up", captura `captures/fase5/f5-newgame-3-15000.png`, vista).
  RSS qemu+llvmpipe ~765 MiB RGBA8 / ~683 MiB DXT16 (só ordem de grandeza). Correções: C do jogo com gcc (clang dava
  exit 97 no SEH do CRT), pastas `Profiles\Profile N` criadas pelo lançador. Branch `linux-platform` até a5a9851.
  Detalhe e comando do 1.º teste no aparelho: `experiments/2026-12-22-fase5-integracao.md`.
  Pendência de pacote: FFmpeg (libav*.so.61) — se o dArkOS não tiver, compilar FFmpeg mínima só com Bink.
- R36S (22/12 06:30): <ip-do-console> é o único SSH da rede = OpenSSH 10.0p2 Debian 13 + "ArkOS Browser by Filebrowser"
  na porta 80 → quase certo o R36S reinstalado; chave ed25519 SHA256:9UNDGASq…rhKA; login padrão recusado.

- Alvos: R36S **e RG52 Mini** (pedido do usuário 22/12; painel retrato 720x1280 usado deitado → present girado +
  pillarbox 4:3, EGL do RK3562; RG52 ainda não chegou — validar com rotação forçada no R36S).
- Pedidos do usuário 22/12 em execução: pular cutscenes (warp direto ao camp), botões sem resposta (B/A clicam no
  menu, direcional move cursor), resolução interna menor (480x360 → até 320x240 se preciso, com legibilidade).

## R36S 22/12/2026 (diário: `experiments/2026-12-22-r36s-teste.md`, capturas `captures/r36s/<teste>/`)
- Instalado: `/roms/ports/Psychonauts.sh` + `/roms/ports/psychonauts/` com **v11** sha256 `126279c6…73b79`
  (commit c5617ce em `linux-platform`, também em `upstream/wt-linux`), `conf/internal-res` = 480x360 (padrão).
  Guardados no cartão: `psychonauts.aarch64.v3`, `.v9`; lançador antigo em `/home/ark/Psychonauts.sh.v3-orig`.
- Rodou: ES 3.2 r13p0 Mali-G31, 514 shaders (34,8 s compilação + 23,6 s link na 1.ª vez), Bink, som pelo OpenAL
  (mixer ativo no log), saída limpa por SIGTERM/Select+Start com ES voltando, governadores restaurados, volume 40%.
- Medido (relógio real, `PSYNX_REAL_CLOCK_AT`/warp `PSYNX_LUA_AT=600:LoadNewLevel('CAMA')`):
  título 33,4 ms (30 fps travado); tutorial 57–70 ms; camp olhando parede (warp1, 640x480) 73,6–76 ms
  (game thread 65 ms CPU, render 54 ms ocupada/26 ms swap); **camp câmera aberta 640x480 (res640f) 173–176 ms**
  (game thread 115–119 ms CPU + 46 ms esperando o desenho; render 153–156 ms ocupada, 83 ms CPU, 46 ms swap);
  mesma cena 480x360 (res480e) 168–174 ms (render 85 ms CPU, swap 35 ms). Temperatura 78–83 °C, CPU cai a 1008 MHz
  e GPU a 400 em poucos minutos. RSS 600–620 MB no camp, GPU ~66 MB no título. Carregar o CAMA leva ~90 s.
- Resolução: a do jogo é 640x480 (CreateDevice; 624x441 = área cliente da janela Windows), present 1:1 no painel.
  480x360 tem texto/HUD legíveis (capturas res480c/res480e) e ganha só na GPU (~11 ms de swap); o limite é CPU →
  padrão 480x360, degraus menores ainda possíveis (conf/internal-res).
- Corrigido no aparelho: espera de lock no leave/inputs com render thread (v5/v7, tutorial game thread 44→32 ms);
  cursor do caderno: A e L3 clicam, direcional move, B chega ao jogo (v11; B clicando prendia na lista de itens).
  Botões "sem resposta" vistos pelo usuário eram testes com `PSYNX_PAD_SCRIPT` (ignora o pad físico); lançado sem
  variáveis, o evdev e o jogo recebem o pad (ctl1).
- RG52 Mini: present girado (quad, 270° automático em modo retrato, `PSYNX_ROTATE`), 4:3 com barras, `PSYNX_STRETCH`;
  provado no R36S com `PSYNX_ROTATE=270` por captura da janela (rot270). SDL2 do sistema faz o EGL (sem DRM próprio,
  o problema 0x3000 do RK3562 não deve se aplicar — inferência). **Não testado no RG52.**
- Descartado: afinidade (aff0, ruído); DisplaySettings.ini e `-width/-height` (não mudam o back buffer).
  Atenção: /tmp do R36S é tmpfs → saídas de teste lá encheram o zram (corrigido: `/home/ark/psytests`).

## Otimização 22/12/2026 (diário: `experiments/2026-12-22-otimizacao.md`; base: `entries/recomp-r36s-cpu-render-optimization.md`)
- **Instalado como padrão: v17** sha256 `bb029b94…ac84e4` (commit 53e64a3 em `linux-platform`, ff em `upstream/wt-linux`;
  `--fast --pgo-use`, perfil em `pgo/pgo1-v17.tar.xz`). Anterior guardado como `psychonauts.aarch64.v11`. Pacote atualizado.
- Camp câmera aberta 480x360 (cena padrão, resfriado ≤66 °C antes): v12 150 ms → pool UP+faixa 140 → fila compacta+cache
  de textura 134 → PGO **122–124** (teste final sem variáveis: 125–128 ms ≈ 8 fps; thread do jogo 105–108 ms CPU a
  1008 MHz, render 76–80 ms CPU + 35 swap; 80 °C).
- **Teto medido:** com a GPU desligada (`PSYNX_PROBE=nodraw`) a thread do jogo sozinha leva 96,5 ms a 1296 MHz (~10 fps)
  → 30 fps no camp aberto exigiria ~3x menos CPU no código traduzido; nenhuma flag/config chega lá.
- Descartados com número: x87 float (double ≤1% das instruções quentes), 320x240 (122 ms = igual, a GPU não é o limite),
  GPU a 400 MHz (131 ms, pior; CPU segue 1008), `-mtls-size=24` (+9% instruções), --fast sozinho (ruído; mantido).

## Otimização sessão 2 — 22/12/2026 tarde (mesmo diário, seção "Sessão 2")
- **Instalado como padrão: v19** sha256 `ed980179…cae71` (v17 + `PSYNX_LUA_AT` de vários passos + teto do plano distante),
  **sem commit** no `~/work/psychonauts-nx` (2 mudanças em `runtime/guest/d3d9_frame_fixture.h`); v17 guardado no cartão
  como `psychonauts.aarch64.v17b`, lançador antigo em `/home/ark/Psychonauts.sh.v17-orig`. Pacote atualizado.
- Achado: com a cena desligada (`DebugHookVars(1,'ShowScene',0)`) a thread do jogo cai a **24 ms**: ~3/4 do quadro é o jogo
  percorrendo a cena até o horizonte (CAMA pede far plane 100010). Categorias `Show*`, detail culling, shader LOD,
  reflexos: ruído. **Teto do plano distante** (`conf/view-distance`, padrão 6000, 0 = original) → camp aberto
  **125 → 88–90 ms** (~11 fps), floresta do fundo vira silhueta; 4000 ≈ 63 ms (~16 fps) sem o fundo.
- 30 fps no camp aberto: inalcançável no R36S (a distância 1000 ainda dá 51 ms; simulação ~24 ms a 1296 MHz).

## Ritmo por vblank — 22/12/2026 noite (mesmo diário, seção "Sessão 3")
- Commit do v19 feito: **5dc4caf** em `linux-platform` (WSL e `upstream/wt-linux`). Distância mantida em 6000 (sem retorno do
  usuário ainda).
- **Instalado: v20e** sha256 `0aaf020c…59c6fe` = v19 + `PSYNX_PACING=vblank` (contador de vblank do DRM, N por atrasos com prazo
  para descer) + `PSYNX_PACING_LOG=1` + `conf/fps-steady` → vblank. Lançador lê `conf/pacing` (vblank|adaptive|vsync).
  **Padrão continua adaptive.** Mudanças v20 sem commit.
- Camp aberto: adaptive 5/6/7 refreshes = 45/44/8%, 94,5 ms; vblank 11/72/15%, ~100 ms (10 fps mais regulares, −6% na média).
  Melhor ao olho? Só o usuário diz.

## Queda e corte de coisas pequenas — 25/12/2026 (`experiments/2026-12-25-coisas-pequenas-e-queda.md`)
- **O jogo caiu na sessão do usuário de 22/12** (`_CIpow` de 0 elevado a 1,727 recusado). Corrigido no v25; conta conferida em qemu, cena da queda desconhecida.
- **Instalado: v25** sha256 `0c976c24…81b50e3`: personagens/objetos inteiros e peças do cenário com menos de 24 px não são desenhados
  (`conf/small-parts`, 0 desliga). Camp aberto 99 → **84 ms** no mesmo estado térmico; cabanas 172 → 135; fases fechadas iguais.
- Voltar: `psychonauts.aarch64.v20e` no cartão + `/home/ark/Psychonauts.sh.v20e-orig`.
- `Profile 1/SavedGame0` do cartão é um save de teste (camp); ver "Erros" no diário. Os testes agora usam cópia dos dados e volume 0.
- **Falta o usuário:** ver se objetos ao longe surgindo incomodam, e se a queda não volta.

- Last confirmed result: v19 + lançador padrão roda no R36S do título ao camp; camp aberto 88–90 ms, título e camp
  conferidos por captura (`captures/r36s/f2/frames/`).
- Current blocker: CPU da thread do jogo (77 ms no camp aberto com distância 6000).
- Next test: usuário jogar o v20e (controle, som, saves, fluidez) e dizer se o horizonte a 6000 incomoda em outros lugares
  (se incomodar: 8000 ou 0 em `conf/view-distance`); comparar o camp com e sem `conf/pacing` contendo `vblank`
  (se o vblank parecer melhor, vira padrão).
- Validation: local ok / device rodou / visual por captura (título, camp) / audio: mixer ativo, usuário não
  confirmou / controls: evdev+jogo recebem, mapa a confirmar pelo usuário / saves: perfil criado, recarga não testada
