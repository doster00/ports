# Estado do projeto

- Atualizado em: 08/12/2026
- Objetivo: Beat Cop jogável no R36S (dArkOS, <ip-do-console>).
- Origem: `<downloads>/Beat Cop.zip` = port pronto de terceiros (estilo PortMaster): box64 + build Linux
  x86_64 do jogo (Unity **5.5.3f1** Mono, Wwise) + gptokeyb. Launcher original exige X11/`glxinfo` (feito para CFW com X11);
  no dArkOS sai com "Display manager not found". Original guardado em `/roms/ports/BeatCop/BeatCop.sh.orig`.
- Nosso launcher: `launcher/Beat Cop.sh` (sha256 4cd38494f5626302), instalado em `/roms/ports/Beat Cop.sh`.
  Westonpack `weston_pkg_0.2` (headless noop kiosk **crusty_glx_core4es**) + `-force-gfx-direct` + box64 `BIGBLOCK=0 STRONGMEM=1`
  + `libs.core4es/libGL.so.1` corrigida na frente do `LD_LIBRARY_PATH` (gerada por `tools/patch_core4es_drawbuffer.py`, 22db26f93c72fb73).
- Último resultado (SSH, ES parado): splash → **MainMenu** estável 5 min; RSS 600 MB, 257 MB disponíveis, CPU ~110%, 70 °C.
- Hipóteses descartadas:
  - gl4es (2.1): sem `-force-gfx-direct` SIGSEGV no Mono ao listar extensões; com ele, sai com código 1 (Unity 5.5 Linux quer GL 3.2).
  - `-force-opengl` (legado): mesma saída 1.
  - Áudio: com ALSA nulo cai igual. BIGBLOCK=0 sozinho não resolve.
  - Causa real: core4es `glDrawBuffer` = `puts("Stub3"); exit(1)` → "pure virtual method called". Corrigido com no-op.
- Validação: aparelho sim (processo + log até MainMenu) / **imagem não confirmada** / som não confirmado / controle / saves não testados.
- Limitações: glDrawBuffer ignorado (pode afetar render targets); com o ES aberto sobram ~100 MB → risco de falta de memória no jogo.
- Próximo: usuário abrir pelo menu Ports e confirmar imagem, som e controle; se faltar RAM, launcher fechar o ES (`entries/launcher-closes-es.md`).

## 08/12/2026 (noite): aberto pelo menu, controle não responde

- usuário abriu pelo menu Ports: o jogo abre e fica no **menu principal**, mas **nenhum controle funciona e não aparece cursor de mouse**.
  Memória com o ES aberto: ~220 MB disponíveis, estável por 2 min (Player.log sem erro; só `AK Error: Voice Starvation` do Wwise e stubs `glPolygonMode`).
  Achado lateral: o core4es converte shaders com dois samplers na mesma `binding = 0` (`_MainTex`/`_MainTexBlurred`) → possível erro de imagem em efeitos.
- Caminho da entrada medido com o jogo aberto (sem mexer nele):
  - gptokeyb roda (modo UINPUT) e cria `Fake Keyboard` (`event4`); o mapa `BeatCop.gptk` é teclado (WASD, Enter, Esc) + **mouse** (analógicos = movimento, B/L1 = clique esquerdo, A/R1 = direito).
  - `wp_weston -B headless --renderer=noop` abre `event0/3/4` (o headless do Westonpack lê entrada); o processo do jogo também abre `event0/2/3/4` (crusty + joystick do Unity).
  - `EVIOCGRAB` de teste em event0/2/3/4: todos livres (ninguém agarra).
  - Xwayland: `_NET_ACTIVE_WINDOW` = 0x600002 "Beat Cop", tela cheia, aceita foco.
  - Shift + movimento relativo escritos em `event4` **chegam à janela** (`xev -id 0x600002`: KeyPress/KeyRelease/MotionNotify).
- Conclusão parcial: botão → gptokeyb → Weston → X funciona; a falha fica entre o X e o Unity, ou é só **cursor invisível**.
  Hipótese principal: o jogo tem cursor próprio (`CustomCursor` no Assembly-CSharp, usa `CursorMode`) desenhado como cursor de hardware do X,
  que no crusty/noop nunca chega à tela. Alternativas: Unity 5.5 lê o mouse por XInput2, ou o crusty intercepta a posição (string "Could not query pointer position").
- Pendente: decompilar `CustomCursor` (`work/managed/` tem as DLLs, só para estudo local; `ilspycmd -t CustomCursor` demorou >3 min e não terminou nesta sessão);
  perguntar ao usuário se o direcional/Start/Esc mudam algo no menu e se cliques às cegas acertam itens.
- Próximo: se for cursor de hardware, patch Cecil para `CursorMode.ForceSoftware` (como no Skul); senão `xev` com o usuário mexendo o analógico para ver posição/botões.
- **Confirmado (decompilação, 09/12):** `CustomCursor._change` chama `Cursor.SetCursor(tex, hotspot, (CursorMode)0)` = `CursorMode.Auto` (cursor de **hardware**) em todos os 6 casos, desde o `Awake`.
  Correção a fazer: trocar o `ldc.i4.0` do 3.º argumento por `ldc.i4.1` (`ForceSoftware`) nas 6 chamadas, via Cecil, guardando `Assembly-CSharp.dll.orig`. Depois testar com o usuário se o cursor aparece e os cliques funcionam.
