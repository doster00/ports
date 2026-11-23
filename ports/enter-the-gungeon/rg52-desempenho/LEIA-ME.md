# Enter the Gungeon no RG52 Mini: desempenho (22/11/2026)

Medido com `etgbench.sh` no aparelho (ES parado, `perfmax` como o ES faz, título → A → Breach parada,
média dos últimos ~60 s). Port do pmunity (rota android, Mono ARMv7, texturas ASTC).

| configuração | Breach (fps) | observação |
|---|---|---|
| como instalado: opções do jogo em Alto, Uniform Scaling 1280x720 | 14,0 | título também 14; SoC 60 → 78 °C |
| opções do jogo no Baixo (luz Low, shaders Low, reflexos off, debris Low) | 44,5 | |
| + Pixel Perfect 960x540 (`UA_RENDER_SIZE`) + camadas do ua_host (port.env) | 52–53 | **escolhida** |
| igual, mas iluminação Alta | 38,5 | p99 ~60 ms, mais travadinhas; luz bem mais bonita (light-4.png) |

- Opções gráficas ficam em `data/external/SlotA.options` (JSON puro). Debris para em Low (Very Low muda
  regras do jogo, ver docs/porting.md do pmunity).
- `port.env` desta pasta é o que está no aparelho: render 960x540 e thread de apresentação só em painel
  1280x720; FUTEX_SPIN, PROGCACHE, JIT_WARM=2, GC_GROW, GL_REC=2 (só com swap).
- Compressão de texturas (ASTC 4x4) **mantida**: com a luz Alta o jogo já é limitado pela GPU, e sem a
  conversão as texturas ocupariam ~4x (905 MB contra 249 MB). Não vale enquanto não sobrar folga.
- Não medido: lutas (devem ficar abaixo da Breach), outros andares, som, controle.
- Ideias que ficaram de fora (precisam reconstruir o port; `unity-object-null` foi feito depois, abaixo): `df-render-skip`,
  `inline` (port de referência do pmunity: +8 % nas lutas); UA_RENDER_SIZE por hook `post_install` para
  outras telas.

## Reconstrução (mesmo dia, depois)

- Perfil (`UA_PROF`, Breach, aparelho frio): **60 fps no teto do vsync**, GPU ociosa 21–25 % do quadro, mas a
  thread UnityMain fica 86 % do tempo na CPU: o limite é a CPU. A CPU corta clock acima de 75 °C (trip point),
  por isso depois de alguns minutos a Breach cai para ~52. Os testes de nulo da Unity (`op_Equality`,
  `CompareBaseObjects`, `IsNativeObjectAlive`) aparecem em 17–24 % das amostras.
- Aplicado o asmpatch `unity-object-null` direto no APK do aparelho (`repatch.py`: extrai Managed/, aplica,
  remonta STORE + alinhado em 4). Mudou só `UnityEngine.CoreModule.dll`. Original: `EntertheGungeon.apk.orig`.
  Com vsync: 59–60 fps, sem erro. A/B sem vsync inconclusivo (a rodada do original foi mexida no console).
- `port.toml`: asmpatch + `unity-object-null` e as camadas do ua_host em `[runtime]`, para o próximo pacote.
  `UA_RENDER_SIZE`/`UA_PRESENT_THREAD` ainda só pelo port.env do RG52 (dependem da tela).

## Depois (22/11/2026, à noite)

- O modo 960x540 cortava a imagem no painel (o Codex já tinha visto o mesmo). Desligado no `port.env` (`if false`);
  `SlotA.options` voltou ao `low.options`: opções no Baixo com "Fast Scaling" em 1280x720. Partida do Bruno assim:
  Breach ~44 fps, masmorra 36–42 fps, 610–635 MB de RSS.
- Controles no RG52: o PortMaster declara `ANALOG_STICKS=0`, então o launcher punha o d-pad como analógico e o LB como
  troca (o LB deixava de ser dodge). O RG52 tem dois analógicos: `port.env` zera `UA_DPAD_STICK`/`UA_DPAD_SWAP` lá.
- `UA_PAD_NAME="Microsoft X-Box 360 pad"` (perfil Xbox360Android do InControl): com "Xbox Wireless Controller" o
  retículo ficava preso no canto e o Start não pausava. `UA_KEYMAP=start:escape` foi testado e descartado (põe o jogo
  em teclado e mouse). O Codex resolveu o Start tirando o `guide:b8` do mapeamento SDL do RG52 (fim do `port.env`).
- `port.env` desta pasta é a cópia do aparelho; `UA_INPUT_LOG=1` ficou ligado para diagnóstico.
