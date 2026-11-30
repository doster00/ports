# Estado do New Super Mario Bros. Wii

- Atualizado em 28/11/2026. Objetivo: menu e partida na horizontal, sem distor??o, no painel interno do RG52 Mini.
- Projeto WiiCompiled, recompila??o est?tica. Launcher ativo no projeto local: `rg43h/port/New Super Mario Bros. Wii.sh`. A c?pia `stage/` ? anterior e usa Dawn/Vulkan.
- Evid?ncia local: o launcher original gravava as dimens?es f?sicas reportadas por DRM em `Config.toml`. O WiiCompiled VGX de `~/nsmbw/build-a64-vgx/WiiCompiled` usa SDL3 incorporado e EGL/GLES. O ELF desse bin?rio importa diretamente `glBindFramebuffer` e `glGetIntegerv`.
- Ajuste local: o launcher aplica o shim AArch64 `nsmbw/tools/rg52rot.so` s? no caminho VGX/KMSDRM, com DSI 720?1280 e sem outro conector ativo. Janela 1280?720 e apresenta??o EGL girada. Come?a com 270? (conven??o do patch local do Wario).
- Backup do launcher: `rg43h/New Super Mario Bros. Wii.sh.before-rg52-rotation`. A revers?o r?pida ? `RG52ROT=0` em `nsmbw/port.env`. Para inverter o sentido do giro, use `RG52ROT_DIR=90`.
- Valida??o local: bash -n; ramos de sele??o simulados para RG52, painel horizontal, Dawn, opt-out e HDMI; ELF AArch64 exporta os hooks e requer glibc at? 2.17. O bin?rio VGX inspecionado requer glibc at? 2.38 e n?o foi recompilado.
- Bloqueio: SSH expirou no ?ltimo endere?o registrado. Firmware, launcher e hash da instala??o atual ainda n?o foram confirmados. Nenhuma atualiza??o foi instalada no console.
- Pr?ximo teste: com o jogo fechado, verificar o launcher VGX instalado e fazer backup antes de copiar o launcher corrigido e o shim. Abrir pelo menu Ports, verificar menu e partida visualmente e colher `nsmbw/log.txt`. Procurar as linhas com 720x1280 f?sico, 1280x720 l?gico e `[rg52rot]`. Um swap bem-sucedido n?o comprova imagem.
- Base comum: `D:/Projetos/claude/port-knowledge/entries/rg52mini-sdl3-kmsdrm-rotation.md`.

## R36S ? avalia??o de desempenho em 28/11/2026

- Refer?ncia mais recente documentada no console: VGX PGO `4f203433`, observado no t?tulo a 18,65?19,30 imagens/s com battery saver. ~38 passos/s ? uma estimativa derivada da cad?ncia de desenho, cerca de 63% do alvo de 60. A inspe??o posterior do log da ?ltima partida encontrou a janela descrita abaixo. Falta medi??o direta de passos em fase.
- Gargalo prov?vel: caminho da l?gica na thread do jogo. Com builds anteriores, a thread chegou a 97% de um n?cleo e a GPU ficou em 10?24%. Meia resolu??o, vsync, FIFO e mais frameskip n?o mostraram ganho relevante de velocidade. Trocar o layout PGO de bfd para lld tamb?m n?o trouxe ganho replicado.
- Em perfil de partida com o build anterior `378519ae`, a CPU caiu de 1248 para 1008 MHz com o SoC chegando a 82,7 ?C. Anima??o/matrizes e ?udio aparecem no perfil, com custo espalhado. N?o atribuir esses percentuais ao PGO atual.
- Pr?ximo teste: confirmar SHA256/configura??o do VGX ativo e medir o Mundo 1-1 durante pelo menos 60 s com o console aquecido. Registrar passos de l?gica (contador ou tempo de jogo contra tempo real), imagens/s, CPU por TID, temperatura e frequ?ncia. Em um A/B de limites, registrar tamb?m o governor e o efeito de `perfmax`, pois `NSMBW_CPU_LIMIT=firmware` pula a escrita do teto, mas o launcher local ainda chama `perfmax`. Manter a prote??o t?rmica.
- Se a l?gica seguir lenta com frequ?ncia est?vel, gerar um perfil novo da thread do jogo nesse build e escolher um candidato com custo mensur?vel por passo. Validar som, tempo de jogo e estabilidade. SSH confirmado em <IP do console>. Para novo perfil em fase, ? preciso o jogo aberto e uma partida reproduz?vel.
- Evid?ncia: `rg43h/ESTADO-VGX.md` ?? 0.5?0.12 e `rg43h/vgx-tools/out/r36s-world-1-1-378519ae/`.

### Inspe??o ao vivo do R36S

- SSH confirmou `R36S-V12 2023-08-18 Panel 4`, kernel 4.4.189 e dArkOS com base Debian 13. A compila??o instalada ? PGO `4f2034337dfd48316f7effb155c9e57f` (MD5), SHA256 `b4354087d7d97410ca271f0a6f557bfbc90281f2b30fd179f99a7a7751542b3f`. O jogo estava fechado.
- Configura??o instalada: 640?480, battery saver ligado, interpola??o 0. `port.env` define `NSMBW_CPU_LIMIT=firmware`, `NSMBW_POSE_PROBE=1` e `GXV_SPLIT=1`. `perf` est? presente. O efeito das duas op??es de diagn?stico ? uma quest?o para A/B, n?o uma causa confirmada.
- Na ?ltima janela de fase gravada em `/roms/ports/nsmbw/log.txt`, as oito amostras ap?s a transi??o foram 19,2 / 18,5 / 18,2 / 18,0 / 17,7 / 19,1 / 16,9 / 15,3 imagens/s (m?dia simples 17,86). A CPU passou de 1296 para 1008 MHz quando o SoC registrou 83,1 ?C. As ?ltimas duas amostras foram 16,9 e 15,3. A janela n?o cont?m contador direto de passos, nem identifica o n?mero da fase.
- Pr?xima coleta recomendada: mesma fase, com `GXV_SPLIT` e `NSMBW_POSE_PROBE` tratados como vari?veis separadas. Come?ar com uma edi??o revers?vel por vez e fixar a faixa t?rmica. Prioridade: registrar velocidade real da l?gica e capturar um perfil on-CPU da vers?o PGO instalada em fase.

### Captura em fase do VGX PGO no R36S

- Captura real ap?s a transi??o do mapa, 60,02 s, 59 amostras, PID 19224 e SHA256 igual ao build instalado acima. Cena exata n?o confirmada pelo jogador. T?rmica do SoC de 74,6 a 80,4 ?C. Frequ?ncia observada entre 1008 e 1296 MHz, com 56 de 59 amostras a 1296 MHz. A janela ficou dentro de STAGE e a volta ao mapa ocorreu ap?s seu fim.
- O contador de `dSys_c::execute` registra um lote a cada 120 passos. Na janela capturada, 17 intervalos completos entre lotes somaram 56,54 s, ou 2040 passos a 36,08/s (60% de 60). Tempo medido no console ao ler as linhas do log. A taxa m?dia das 12 leituras VGX da janela foi 18,08 imagens/s.
- CPU do processo 173,8% de um n?cleo. Render TID 19258: 67,5%; thread da l?gica TID 19224: 63,6%; worker Mali TID 19239: 26,5%. As duas threads quentes foram identificadas pelas pilhas, n?o somente pela contagem de ciclos.
- `perf record` on-CPU, 20 s, 3165 amostras do processo e zero perdas nos relat?rios por thread. No jogo, `Audio_HLE_Tick` 18,2% e `vgx::ProcessStream` 16,4% inclusivos; `pthread_mutex_lock` 4,45% pr?prio. No render, `CopyTex` 40,5% inclusivos. Os percentuais s?o por thread e podem sobrepor pilhas. O profiler n?o mede tempo dormindo; a pilha cont?m endere?os sem s?mbolos no driver e avisos de unwinding.
- Evid?ncia em `rg43h/vgx-tools/out/r36s-pgo-4f203433-live/`. Configura??o e build do jogo preservados. O pr?ximo teste ? um A/B de `GXV_SPLIT` na mesma fase e faixa t?rmica, mantendo o contador ligado, ou medir espera da l?gica pela fila de render para confirmar qual etapa limita os passos. A captura atual ? a refer?ncia com split ligado.

### A/B de GXV_SPLIT no Mundo 1-1

- Mesmo R36S e VGX PGO `4f203433`, com pose probe e battery saver ligados. Com split, os primeiros 1080 passos levaram 27,91 s (38,70 passos/s). Sem split, os primeiros 1080 levaram 27,43 s (39,37 passos/s), cerca de +1,7%. A janela completa sem split deu 38,92 passos/s em 58,58 s.
- Resultado: vantagem pequena em uma compara??o manual, com posi??es e temperatura diferentes. Na refer?ncia, uma leitura do teto marcou 1008 MHz. Sem split, as primeiras leituras marcaram 1296 MHz, com SoC chegando a 82,7 ?C. A diferen?a n?o confirma que dividir ou n?o dividir melhora o ritmo sustentado. Ambos ficaram perto de 65% da velocidade original.
- `port.env` original restaurado na abertura da segunda janela; a mudan?a s? vale para o processo do teste. Logs em `rg43h/vgx-tools/out/r36s-pgo-4f203433-split-ab/`. Pr?xima hip?tese: medir tempo de espera pela fila do renderizador e custo por quadro em `CopyTex`, antes de investir em um patch nessa etapa.

### Fila do renderizador medida na 1-1

- Com split desligado e o mesmo build, 55 de 275 amostras (20%) encontraram a thread do jogo bloqueada no futex de `sCv`, vari?vel de condi??o da fila VGX. O endere?o do futex foi identificado pelo mapa PIE e s?mbolo ELF; as pilhas de troca de contexto tamb?m mostram `FrameSink`.
- O renderizador apareceu em ioctl com estado D em `/dev/dri/card0` em 53/275 amostras. A coleta anterior mostrou `CopyTex` com custo on-CPU alto no render. Isso orienta o teste seguinte, mas n?o atribui os ioctls a `CopyTex` nem mede diretamente dura??o da GPU.
- Evid?ncia e m?todo: `rg43h/vgx-tools/out/r36s-pgo-4f203433-waits/RESULTADO.md`. Configura??o original preservada. Pr?xima hip?tese: comparar `GXV_INFLIGHT` 2?3 no 1-1 e medir passos/s, fra??o de bloqueio e estabilidade. Se a capacidade extra n?o ajudar, medir as c?pias no render com o diagn?stico existente `GXV_PROF=2`.

### Teste real da capacidade da fila no Mundo 1-1

- Mesmo PGO e split desligado. Fila 2 de refer?ncia: 38,92 passos/s e 55/275 amostras de espera em uma coleta separada. Fila 3: 38,70 passos/s e 111/505 amostras de espera, com 74,2?82,3 ?C. Nos primeiros 1080 passos, 39,37 contra 39,15. As rodadas manuais n?o foram pareadas por temperatura ou percurso.
- Sem ganho medido. Manter o padr?o de 2. `port.env` original restaurado e validado byte a byte. A sess?o em execu??o tem fila 3 at? sair.
- Evid?ncia em `rg43h/vgx-tools/out/r36s-pgo-4f203433-inflight3/RESULTADO.md`. Pr?ximo teste: `GXV_PROF=2` com fila 2, para medir o custo das c?pias e demais comandos no renderizador.

### Profiling por comando no Mundo 1-1

- `GXV_PROF=2`, PGO 4f203433, fila 2, split desligado. 22 blocos completos de 100 quadros do render: total 26,24 ms/quadro, `CopyTex` 13,28 ms (50,6%, 15 c?pias/quadro), `CopyDisp` 7,92 ms (30,2%), `Draw` 3,84 ms (14,6%). As duas c?pias juntas representam 80,8% do tempo observado no renderizador.
- 37,90 passos/s, 18,96 imagens/s, 146/505 amostras de espera na fila. A medi??o inclui trabalho e esperas s?ncronas das chamadas gr?ficas, n?o tempo atribu?do isoladamente ? GPU. `port.env` original restaurado e verificado.
- Evid?ncia: `rg43h/vgx-tools/out/r36s-pgo-4f203433-gxv-prof/RESULTADO.md`. Pr?ximo passo: classificar as 15 c?pias por tamanho, formato, origem e destino para identificar a candidata a otimiza??o e conferir imagem e ritmo antes/depois.
