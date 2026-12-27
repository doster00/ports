# Slain: Back from Hell — estado

- Atualizado em 21/12/2026. Console: R36S (dArkOSen, 640x480). Projeto criado em 21/12/2026 a partir do zip que já rodava.
- Rota: GOG Linux, Unity 5.3.6p1 Mono, box64 0.4.4 perfil `fast`, `-force-glcore` + Westonpack `crusty_glx_core4es`.
- Instalado no cartão: `dist/` + `build/SlainFix.rel.dll` (md5 a17bf639) + `build/acs.rel.dll` (md5 ec0d7e4e, Assembly-CSharp com a chamada e 3 constantes por
  passo trocadas) + efeitos em ADPCM. Zip igual em `<cópia local>` (contém o jogo: uso privado).

## Resultado medido (R36S)
| Item | Antes | Depois |
|---|---|---|
| Interface (menu, barras, diálogos) | invisível (gl4es) | completa (captura) |
| Abertura até o título | ~60-88 s | ~31 s |
| 1.ª fase, parado no início | 4,7 fps, velocidade 0,72x | 23-25 fps, velocidade 1,00x |
| 1.ª fase, andando e lutando | não medido | 14-18 fps antes dos clocks/partículas; não refeito depois |
| Old Town / Sewers / ponte / Wolf Woods / Wolf Tower | não medido | ~22 / 22 / 18 / 16 / 15 fps, console quente |
| Castelo (última fase) | não medido | ~40 fps |
| Opções entre partidas | apagadas a cada abertura | mantidas |

## Validação
- No aparelho, por captura: menu, HUD, diálogo, morte e volta ao checkpoint, plataforma móvel, Y ataca, B pula, X bloqueia, direcional e START.
- As 13 fases abrem sem fechar o jogo; menor memória livre 78 MB com 110 MB ocupados à força. A cena 12 (Petra) dá exceções também na versão original:
  veio incompleta nos dados e o jogo não passa por ela.
- Select+Start sai em ~4 s; ES, volume e governadores voltam.
- **Falta o usuário:** som (nunca ouvido depois da troca dos efeitos), botões no dedo, esquiva (L1), mana (R1), troca de arma (alavanca direita), fluidez,
  saves entre partidas, abrir pelo menu do ES, jogo longo. `STRONGMEM=0` (perfil `fast`) é risco: se travar, `PMU_BOX64=default` no `port.env`.
- RG52 (tela em pé): giro não tratado nem testado.

## Filtro CRT (23/12/2026)
- Sintoma (usuário): ligar o CRT nas opções fecha o jogo. Log de 23/12 06:20: shaders `Custom/CRT` aceitos, depois `Stub3` e saída.
  `Stub3` = `glDrawBuffer` do core4es (stub que faz `exit(1)`); o Unity o chama quando a câmera tem efeito de imagem (`CRT.OnRenderImage`).
  A base já tinha isso (Beat Cop); a pref `Scanlines` ficou 0, então o jogo abre normal.
- Correção: shim `c4fix/libGL.so.1` (fonte `src/c4fix/`, md5 763c39b6) carregado por `BOX64_LIBGL` no modo core4es; `glDrawBuffer` real sobre
  `glDrawBuffers`, o resto vai ao core4es. `PMU_C4FIX=0` no `port.env` desliga. Launcher `dist/Slain.sh` (ver abaixo) (antes: `.before-c4fix`, md5 234cd7bc;
  no cartão `.bak-1221/Slain.sh.before-c4fix`).
- 1.º teste do usuário (06:34): fechou de novo, `Stub3`. O shim carregava, mas o box64 busca `glXGetProcAddress` no escopo global, onde o
  `libcrusty` (pré-carregado) responde antes e devolve o stub. Prova (`src/c4fix/globaltest.c`): só crusty → stub do core4es; shim em
  `LD_PRELOAD` antes do crusty → shim. Launcher agora passa `WRAPPED_PRELOAD` no ambiente do westonwrap (md5 21f8eebb).
- Validado: autoteste no R36S (dlsym e glXGetProcAddressARB entregam o glDrawBuffer do shim; glClear segue no core4es). **Não testado com o jogo:**
  falta abrir, ligar o CRT e ver imagem e fps (efeito de tela cheia custa GPU; o jogo já está no limite de CPU). `C4FIX_LOG=1` em `PMU_ENV` mostra as chamadas.

## 4:3 na partida (23/12/2026)
- O jogo usa `orthographicSize = (altura/largura) x 2,489` (1,40 em 16:9, 1,87 em 4:3) e cobre a sobra com barras (`Stage.CreateAspectBars`, > 1,41).
- `src/fix/Aspect.cs` (Cecil sobre `build/acs.rel.dll`) → `build/acs.aspect.dll` md5 7858c23a, instalado como `Assembly-CSharp.dll` (antes:
  `Assembly-CSharp.dll.before-aspect`, ec0d7e4e). Troca só as chamadas de `OldCameraFollow.Inititate` e `Stage.CreateAspectBars`.
  `SLAIN_ASPECT` via `PMU_ENV`: `4:3` (padrão, zoom 1,40: mesma altura do 16:9, laterais −25 %), `tall` (1,87 sem barras), `16:9` (original).
- 23/12: usuário confirmou no R36S que ficou ótimo (modo padrão 4:3). Riscos: chefe pode sair pela lateral; `tall` não visto. Zip não refeito.

## Limites
- Limite atual é CPU + calor (82 °C; o kernel baixa a CPU). A mesma cena quente: 12,6 fps com clocks normais, ~16 com `PMU_CLOCKS=1`.
- Resolução já é a nativa (640x480); as faixas pretas eram do jogo (ver 4:3 acima).
- Próximo candidato a ganho: luzes por pixel em `Sprites/Diffuse` (forward, um passe por luz) e as centenas de sprites fora da tela.

## Reverter no cartão
`/roms/ports/slain/.bak-1221/` (Slain.sh, slain.ini, port.env, prefs.orig); `Slain_Data/resources.assets.orig`, `Managed/Assembly-CSharp.dll.orig`;
`truncate -s 228710784 resources.resource`. Ou reinstalar `slain-port-pronto-anterior.zip`.

## Descartado
- gl4es (interface invisível); argumentos `-screen-*` (apagam as preferências); Vorbis comprimido na memória (thread de áudio a 100 %).

## Refazer
`bash src/build.sh src/fix/SlainFix.cs SlainFix` → `build/`; `tools/audio_adpcm.py`; `tools/make_zip.py antigo novo`. Sondas: `src/probe/Probe.cs`, `src/fix/{Probe3,Tour}.cs`.
