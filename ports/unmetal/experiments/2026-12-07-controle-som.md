# 07/12/2026 noite — controle, som e fase (R36S <IP do console>, binário 98a7813a…96c8)

Teste: `NOBUILD=1 CC_GLSHOT=1 AGG_SHOTS=... AGG_INPUT="14:a 20:a 26:a ..." bash scripts/deploy-test.sh 92 "XX_CAPTURE=1"`.

1. **Entra no jogo**: com A no menu, a 1.ª fase (cela, LV 1/HP, dica "Press + to enter the inventory") aparece aos
   ~22 s. Personagem anda pelo direcional (apertos do usuário no HID_SAMPLE). `captures/2026-12-07-input1/`.
2. **fps em fase**: 56–60 (XX_FPS) por ~70 s; uma queda de 7–36 fps de ~5 s no carregamento da fase. RSS 340 MB,
   77 °C, GPU 400–480 MHz, sem STOP.
3. **START não chegava**: nenhum HID_SAMPLE com 0x400 (Plus). O R36S não tem BTN_START no evdev; START = BTN_TRIGGER_HAPPY2
   (b13 no gamecontrollerdb do PortMaster, `start:b13`). `run-test.sh` não chamava `get_controls` (o `UnMetal.sh` chama),
   e `inject.py` mandava BTN_START. Corrigido: `inject.py` usa HAPPY2/HAPPY1 quando falta BTN_START/SELECT;
   `run-test.sh` faz `source control.txt; get_controls` (originais `*.before-controls`).
   Resultado 2.ª rodada: **0x400 chegou ao HID** (3 amostras) com o START injetado. Mas `controls.log` mostrou
   `SDL_GAMECONTROLLERCONFIG` vazio → falta provar que o START **físico** funciona (pelo teste e pelo launcher do ES).
   Captura pós-START (inventário?) não baixada: SSH parou de responder (ping ok).
4. **Som**: o audren gera amostras (`nonzero-samples` 0x25b142, até 33 vozes, ALSA aberto 48 kHz). O silêncio era o
   volume em 0% (o `run-test.sh` zera ao religar o ES). Agora `AGG_VOL=<n>` define o volume durante o teste.
   2.ª rodada com 30%: falta o usuário dizer se ouviu.
5. Proporção: captura GL sai 640x480 cheia (`game=640x360 panel=640x480`), mas captura GL não é a tela; usuário confirma.
6. **Som medido** (binário `12242bd240d0…820f`, `host-peak` no AUDREN_RENDER, original `audren_host.h.before-peak`):
   pico entregue ao SDL/ALSA = 0x27e1 (10.209/32.767, ~-10 dBFS) com 11–15 vozes. Mixer do jogo correto; SDL→`default`
   (dmix 44,1 kHz)→rk817, `Playback Path=SPK_HP`. Mudo = volume: `Playback` 0–237; o run-test deixava 0% no ES
   (o jogo aberto pelo ES herdava 0%) e 30% (=71) ainda é baixo. Volume deixado em 50% para o usuário testar pelo ES.
