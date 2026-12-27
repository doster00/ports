# Valfaris no R36S: estado (20/12/2026)

O port instalado em `/roms/ports/valfaris` veio pronto (pmunity `android` armv7, Unity 2018.4.8f1 Mono, cópia GOG convertida no PC;
o lançador diz "Pre-converted host-side"). A pasta de origem dele não está neste PC. Esta pasta só guarda o diagnóstico e os testes.

## Tela preta: causa e correção
- Em 19/12, o `port.env` ganhou `UA_GL_REC=thread` (com `UA_QUALITY`, `pixel_lights=0`), "título 16,9 → 19,8 fps"; original em
  `port.env.bak-20261219-perf`. Essas medidas e a captura interna (`shot-1.ppm`) mostravam o título, mas **nada chegava ao painel**.
- Prova (20/12, `scripts/run-test.sh`, `scanout.txt` = buffer do painel a cada segundo, de `/sys/kernel/debug/dri/0/summary`):
  - v1, configuração de 19/12: depois do carregamento o painel fica **32 s no mesmo buffer** (nenhum page flip), com o jogo a 21 fps.
  - v2, `UA_GL_REC=off`: o painel alterna entre 3 buffers (os quadros chegam).
- Motivo provável: o modo `thread` do `ua_host` foi validado no G350 junto com a thread de apresentação (`UA_GL_REC=auto` +
  `UA_PRESENT_THREAD`), que não roda com `UA_ASPECT`; aqui a troca de quadro feita pela thread GL não vira page flip no KMSDRM.
- Correção no console: linha do `UA_GL_REC=thread` comentada em `port.env`; a versão anterior está em `port.env.bak-20261220-glrec`.
  `UA_QUALITY` (`pixel_lights=0`) continua. **Falta o usuário confirmar a imagem na tela.**

## Desempenho (título, CPU 1008 MHz, ~79 °C)
| Teste | Configuração | fps | GPU |
|---|---|---|---|
| v2 | sem `UA_GL_REC`, 640x360 | 18–19 | 86–87% |
| v3 | sem `UA_GL_REC`, 512x288 | 17–18 | 75–86% |

Resolução interna menor não ajuda: o limite não é preencher pixels. Próximo passo: perfil dentro da fase (custo por desenho:
`UA_GL_TRACE`, `UA_PROF`), e medir o caminho validado no G350 (`UA_PRESENT_THREAD=1` + `UA_GL_REC=auto`, sem `UA_ASPECT`),
sempre conferindo o page flip em `scanout.txt`. Som e controle: não testados.

## Controle (23/12/2026)
- Testado `UA_PAD_LAYOUT=nintendo` (pular no botão de baixo). usuário achou melhor para jogar, mas as dicas do jogo ("X para a pistola") passam a
  não bater com as letras do R36S (o X do jogo ficou no Y). **Revertido a pedido dele**: botões pela letra, como antes.

## 4:3 e desempenho (23/12/2026, R36S, testes t43a–t43g em `captures/`, roteiro `scripts/run-test2.sh` = Continue por "a" aos 45-90 s)
- O jogo (mesmo estúdio do Slain) calcula o zoom pela tela e cobre o excesso com barras (`Stage.GetAspectSpacing`). Patch Cecil
  `src/Aspect43.cs` → `build/Assembly-CSharp.aspect43.dll` (md5 c95beacd), posto no APK por `src/apk_replace.py` (roda no console, 40 s;
  original em `Valfaris.apk.orig`). Faz: sem barras; não reaplica a resolução do save (`Persistence.Awake`: o save de 640x360 deixava a imagem
  colada embaixo, t43a); câmera desce pela diferença de zoom (`Calculations.PortCamShift` em `StageCam.UpdatePosition`) para o topo ficar
  igual ao 16:9 (a arte acaba ali: cortes retos no alto, relato do usuário + t43d). Em 16:9 nada muda.
  - Descartado: corte lateral (zoom de 16:9, `crop`): a câmera adianta para o lado e o personagem sumia (usuário).
- `port.env`: só se `DISPLAY_WIDTH*3 == DISPLAY_HEIGHT*4` → `ASPECT=4:3`, render 640x480, `UA_PRESENT_THREAD=full`, `UA_GL_REC=auto`;
  launcher sem `UA_ASPECT` nesse caso (bloqueava a thread; backup `valfaris/Valfaris.sh.bak-20261223-aspect`; `port.env.bak-20261223-aspect`).
| Teste | Configuração | fps no trecho | Obs. |
|---|---|---|---|
| t43b | 640x360 colado embaixo (save) | ~20 | menos pixels |
| t43c | 4:3 alto, 640x480 | 17–18 | GPU 61–71 %, CPU 1008 MHz (limite térmico 70 °C) |
| t43d | + GPU/RAM `performance` | 16,4 | GPU continuou 400 MHz (térmico): descartado |
| t43f | + `UA_PRESENT_THREAD=full` + `UA_GL_REC=auto` | 22–31 | GPU 99 %, 78 °C; páginas trocam (scanout); imagem pela `wshot` |
| t43g | + render 512x384 (80 %, padrão agora) | 38–42 no mesmo intervalo (24–42 no todo) | hitch 1–4 depois do início; 79–82 °C |
| t43h | + `UA_FRAME_RATE=30` | 17–36, p99 130–280 ms | não resolve o engasgo (usuário: "ainda engasgado"): descartado |
| t43i | `UA_JIT_LOG=1` | 33–38 | quadros de 100–420 ms: parte JIT (ex. 208 de 424 ms), parte outro custo; 9 s de JIT na sessão |
| t43l/m | `UA_JIT_WARM=2` (2 aberturas) | 38 | 2.ª: 1.269 métodos antes (1.199 esperando .cctor: sem sonda p/ 2018.4); carga 7,1→5,6 s |
| t43n | + `vsyncpace.so` (30 pelo vblank, `VF_PRELOAD`) | **30,0** | 0 atrasados após a carga; quadros longos 0–3/10 s (antes 5–14); GPU 76–84 %, ~80 °C |

**Configuração final na tela 4:3 (port.env + launcher do console):** 4:3 alto com câmera deslocada, render 512x384, `UA_PRESENT_THREAD=full`,
`UA_GL_REC=auto`, vsyncpace, `UA_JIT_WARM=2`. Launcher: sem `UA_ASPECT` na tela 4:3 e `VF_PRELOAD` só no ua_host (backup
`valfaris/Valfaris.sh.bak-20261223-aspect`). **Falta o usuário jogar pelo menu e confirmar fluidez e imagem.** Telas não 4:3: nada muda (16:9 como antes).

### Travadas em luta (23/12/2026, tarde)
- usuário: "ainda apresenta alguns travamentos", em lutas/explosões.
- t43o/t43p: `UA_INPUT_SCRIPT` (`scripts/vf-fight.sh`, via `PRE='. /tmp/vf-fight.sh'`) **não lutou**: abriu o menu de pausa/inventário
  (capturas de t43o). As travadas de 1–5 s de t43o são abertura de menu (UnityMain parada em `pthread_cond_clockwait` dentro da libunity,
  amostras "no answer"), não combate.
- t43p com `UA_GL_PROGLOG=1`: 0 links, 20 programas do `UnityShaderCache` em < 1 ms cada → **compilação de shader descartada**.
  `gc 0` em todo o jogo (heap 64 MB) → **GC descartado**.
- Em andamento: `port.env` com `UA_HITCH_TRACE=60 UA_HITCH_EVERY=10 UA_GL_PROGLOG=1` (backup `port.env.bak-20261223-hitch`)
  para o usuário jogar uma luta pelo menu; ler `log.txt` (ou `log.prev.txt`) depois. **Remover a linha ao terminar.**
- Não testado: fases pesadas (o roteiro só cobre o início da 1.ª fase); RG52/16:9 com o APK novo (o patch é neutro lá, por leitura do código).
- Injeção: sem a troca de botões o "A" do jogo é `BTN_EAST` ("b" no inject.py).
- A captura interna `shot-*` sai escura com a thread (lê o quadro linear); a real é `wshot-*` (janela).

### Travadas a cada acerto (23/12/2026, noite): FMOD saturado
- Pedido do usuário: "a cada acerto no inimigo, seja via tiro ou espada, o jogo trava".
- `captures/hitch-1123/log.txt` (sessão do usuário, `UA_HITCH_TRACE=60`; resumo por `scripts/hitchsum.py`): travadas de 0,8–3,9 s em plena fase,
  `gc 0`; a UnityMain está **parada** num futex (`libc+0x67b48` ← `ua_host+0xfd82b` ← `libunity+0xe3d480`, 809 de ~1100 amostras), não ocupada:
  o atraso vem de outra thread.
- `captures/ths-1/` (amostrador de todas as threads `vf-ths.sh`, usuário lutando; `scripts/thsum.py`): **`FMOD mixer thread` a 75–92 % de um núcleo
  o tempo todo, até no título** (CPU travada em 1008 MHz); nas travadas de 1,8–3,8 s ela está em 'R' quase sempre. UnityMain 70–87 % na fase.
- Causa provável: cada `SoundAudioSource` (16 sfx + 4 UI + cada `SoundLooper`) leva um `AudioReverbFilter` (DSP SFX Reverb do FMOD), mixado a 48 kHz.
  Golpe = mais vozes → o mixer passa de 100 % → a thread principal espera o FMOD.
- O jogo tem também um "hit stop" de propósito (`Stage.ApplyHitStop` → `FreezeFrame`, `timeScale=0` por tempo real); curto, não é a travada.
- Teste 1 (armado): `UA_AUDIO_RATE=24000` no `port.env` (backup `port.env.bak-20261223-audio`); amostrador leve `vf-thcpu.sh` (1 s) → `/tmp/vf-a24.txt`.
  Se não bastar: patch Cecil desligando o `AudioReverbFilter` (`enabled=false` em `SoundAudioSource.Initiate`).
- Teste 1, 1.ª abertura (usuário, `captures/a24/`): **caiu aos 30,5 s**, logo após carregar a fase: `F/mono: * Assertion: should not be reached at mini.c:2215`
  (SIGSEGV, exit 139) na **2.ª thread "UnityMain"** (nasce na carga da fase junto com "FMOD file thread" e "EnlightenWorker"; na sessão ths-1 ela
  existiu sem queda). Lista do jitwarm igual à sessão anterior (4762), jitwarm já terminado aos ~5 s; o jogo não tem callback de áudio gerenciado.
  Primeira vez que aparece em todos os logs. Ainda não se sabe se é efeito do 24 kHz ou uma corrida rara: repetir a mesma configuração.
  Log guardado no console em `log.crash-20261223-a24.txt`.
- Teste 1, 2.ª abertura (`captures/a24b/`): sem queda; carga da fase 29 s (tela preta relatada pelo usuário); travadas de 1,3–3,3 s continuam;
  **FMOD mixer 73–90 % de um núcleo, igual a 48 kHz** → `UA_AUDIO_RATE=24000` sem efeito medido: **removido** do `port.env`.
  Custo fixo mesmo no título = coerente com ~20 `AudioReverbFilter` sempre processando.
- Teste 2 (armado): `build/Assembly-CSharp.aspect43-noreverb.dll` (md5 b5ac8199, `src/NoReverb.cs`, por cima do 4:3) posto no APK pelo
  `/tmp/vf-nr.sh` ao fechar o jogo; APK anterior (4:3, c95beacd) em `Valfaris.apk.before-noreverb`; amostrador → `/tmp/vf-nr.txt`.
- Teste 2 (`captures/nr/`, APK com noreverb b5ac8199): **FMOD mixer some do topo (< 5 % de um núcleo; antes 75–92 %)**. Mas ao carregar o save o jogo
  **travou** (UnityMain 100 %, último quadro aos 49,6 s, morto com 137). Amostras: laço em `HekatePedestal.RoutineAddPointOfInterest` — defeito do
  próprio jogo: `while (counter<2) { if (Stage.CanUpdate) { ...; yield return null; } }` gira sem yield se retomado com `timeScale 0`/pausa.
  Mesmo padrão em `Bomber.RoutineAscend` (hit stop durante a subida do Bomber travaria igual). Varredura das demais corrotinas: só esses dois.
- Correção: `src/PedestalFix.cs` (o `brfalse` depois de `get_CanUpdate` vai para o próprio yield: com o tempo parado espera um quadro).
  `build/Assembly-CSharp.aspect43-noreverb-ped.dll` md5 **6368b38f** = 4:3 + noreverb + laços; no APK do console às 12:28 (IP agora <ip-do-console>).
  APK só com 4:3 em `Valfaris.apk.before-noreverb`. Amostrador → `/tmp/vf-ped.txt`. Falta o usuário jogar.
- Teste 3 (`captures/ped/`, APK 6368b38f): caiu de novo com `mini.c:2215` na 2.ª thread "UnityMain", 0,5 s depois da carga de 14 s da fase.
  As duas quedas (a24 e ped) vieram logo após a carga longa, quando o `UA_HITCH_TRACE` (ligado às 09:30) manda sinais à "UnityMain" a cada 10 ms;
  na carga nasce uma 2.ª thread com esse nome (com "FMOD file thread" e "EnlightenWorker") → sinal numa thread no meio do JIT = assertion.
  Nenhuma queda antes do traço. **`UA_HITCH_TRACE`/`UA_GL_PROGLOG` removidos** (backup `port.env.bak-20261223-hitchon`); log em
  `log.crash-20261223-ped.txt`. Amostrador → `/tmp/vf-fin.txt`.
- Teste 4 (usuário, sem o traço, APK 6368b38f): **"melhorou demais"**. Sessão `captures/fin/`: FMOD mixer 6–7 %, UnityMain 85–95 % na luta a 30 fps.

### Resolução e trava de 30 (23/12/2026 noite; `scripts/run-test3.sh` + `r36s-test3.sh`, IP <ip-do-console>; `scripts/vfsum.py p0..p4`, trecho ≥ 70 s, parado na fase)
| Teste | Configuração | fps | p99 | GPU | °C |
|---|---|---|---|---|---|
| p0 | 512x384, vsyncpace, clocks do perfmax (CPU 1008 / GPU 400) | 30,0 | 44,8 | 75 % | 73–78 |
| p1 | + teto CPU 1296 / GPU 600 | 30,0 | 44,9 | 73 % | 80–81 (térmico volta a 1008/400) |
| p2 | p1 sem vsyncpace (sem trava) | 39,2 | 51,3 | 99 % | 81–83, quadros irregulares (16/33 ms) |
| p3 | p1 + 640x480 | 28,8 | 73,4 | 99 % | não segura 30 |
| p4 | p1 + 576x432 | **30,0** | 45,9 | 92 % | 80–83 |
- Clocks altos: sem ganho (o `power_allocator` derruba a ~78 °C); não usados. **`port.env`: render 90 % = 576x432** (backup `port.env.bak-20261223-512`).
  Sem trava (~39 fps irregular): opção, se o usuário preferir, `VF_PRELOAD=` no `port.env`. Falta o usuário avaliar 576x432 jogando (lutas pesadas: margem de 8 % na GPU).
