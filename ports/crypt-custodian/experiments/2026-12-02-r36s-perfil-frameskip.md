# 02/12/2026 (sessão 6) — R36S: perfil da fase e pulo de desenho (CC_FRAMESKIP)

Contexto: o runner GameMaker anda 1 passo por quadro (60 passos/s); a ~29,5 fps o jogo fica em câmera lenta (doster00).
Roteiro igual ao de `2026-12-02-r36s-memoria.md`: B a cada 3 s de 100 a 160 s, `CC_TEX_HALF=1`, R36S $CONSOLE_IP, render 640x360.

## Perfil (binário 3fd29bcc, XX_PROF=1, perf 8 s em t=140 na thread principal)
- Thread principal ~100% de CPU (top 82–100%); `CC_PRESENT_STATS waits=0` → não espera GPU nem apresentação.
- 30 ms/quadro. perf por DSO: **main.text.seg 54%** (código do jogo + runner YYC, inclui o evento Draw do GML),
  libmali 24,5%, kernel 7,7%, sdk.text 7,6%, cryptcustodian-nx 3,8%, libc 1,8%.
- XX_PROF por quadro: draw ~3,9 ms, fbo ~3,5 ms, swap (entrega à thread) ~0,5 ms; 78 draws, 10 fbo binds/quadro.
- Conclusão: GL/driver ≈ 8–9 ms de 30; o resto é CPU do jogo (lógica + montagem de vértices do Draw, sem separação possível sem símbolos).

## CC_FRAMESKIP=1 (novo, padrão desligado) — binário `70099dfe7673c35f`
Remendo em `src/tools/build.py`: em quadros alternados `glClear/glDrawArrays/glDrawElements` viram no-op e o
`eglSwapBuffers` volta sem apresentar; uploads de textura/estado continuam. Lógica do jogo roda todo quadro.
Original: `build/bin/cryptcustodian-nx.before-fskip` (3fd29bcc).

| | passos/s (XX_FPS) | imagem | perf main.text / mali |
|---|---|---|---|
| desligado | ~29,5 (28–34) | ~29,5 | 54% / 24,5% |
| CC_FRAMESKIP=1 | **~40,5–43** (quedas a 31–36 em troca de cena) | ~20–21 | 61% / 16% |

Velocidade do jogo ≈ 0,49x → ~0,70x. Imagem conferida por glReadPixels (`captures/r36s-fskip/shot-150/165.png`):
fase, HUD e personagem corretos (sem faixas na captura = defeito já conhecido da captura).
Não basta para 60: a CPU do jogo sozinha (~22 ms no quadro pulado) já passa de 16,7 ms.

## Ferramentas
- `scripts/deploy-test.sh` agora repassa `CC_GLSHOT` (kmsgrab falha no R36S: "Failed to get framebuffer").

## Próximo
- doster00 sentir se 0,7x com 20 fps de imagem é melhor que 0,5x com 30 (`CC_FRAMESKIP=1` no port.env; lançador não mudou).
- Ganho maior exigiria pular o evento Draw dentro do runner (achar o laço de eventos em main.text) ou um passo
  ajustável por tempo — trabalho de diagnóstico, não mecânico.
