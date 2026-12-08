# 07/12/2026 noite — emulação de função fixa (R36S <IP do console>)

Código: `src/cc/um_ff.h` (novo) + 5 âncoras em `src/tools/build.py` (include antes do shim_glUseProgram, desvio no
shim_glDrawArrays com prog=0, glEnable/glDisable de GL_TEXTURE_2D/ALPHA_TEST, `glVertexAttrib4f` no stub) e GPA em `cc_shims.h`.
`UM_FF=0` desliga; `UM_FF_LOG=n` registra os n primeiros draws.

Teste: `NOBUILD=1 CC_GLSHOT=1 AGG_SHOTS="10 20 30" bash scripts/deploy-test.sh 35 "XX_CAPTURE=1 UM_FF_LOG=3"`.

1. `f2c07537…` (só shader + VBO): `UM_FF_DRAW mode=0x7` → o jogo usa **GL_QUADS** (inexistente no GLES); vértices float3,
   cor float4, texcoord float2, MVP identidade, TexEnv sempre MODULATE. Nada desenhado.
2. `e569cc0b…` (+ EBO fixo 2 triângulos/quad no VAO próprio): menu aparece, mas em 1/4 da tela (canto inferior esquerdo).
   Causa: RT 1280x720 do jogo vem com dados no glTexImage2D (não é reduzida, real 1280x720), mas `xx_should_scale_bound_rt`
   reduzia todo viewport 1280x720 para 640x360. `captures/2026-12-07-ff2/`.
3. `98a7813a72bcac595594fa38e7bd1e78fa78ffc7eed8c23f07388f78d55596c8` (redução só no FBO 0 / RT reduzida): **menu de título
   completo** (logo, START NEW GAME/OPTIONS/ACHIEVEMENTS/CREDITS, Save Slot ALPHA, v1.2.0) a 60 fps. `captures/2026-12-07-ff3/`.
   Captura é GL (glReadPixels), não foto da tela: falta o usuário confirmar. A imagem ocupa 640x480 inteiro (16:9 esticado?)
   apesar de `XX_ASPECT=preserve`: conferir na tela.
