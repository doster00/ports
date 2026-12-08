# 07/12/2026 noite — tela preta no R36S (<IP do console>)

Binário inicial `211c2a97…66cc`; depois da correção RGB8 `4faf62a8f3287241224bff958b5debf4bc364f759a34e5b4ffdd63c960399abb`.

1. `GB_FBO_STATS=2 GB_DIAG_FRAME=1200`, `CC_GLSHOT=1`, `XX_CAPTURE=1`: por quadro, bind FBO 5 → clear → 3 drawArrays →
   bind 0 (FBO do runtime, hw=1) → clear + 1 drawArrays (composição). Nenhum bind vazio (`GB_FBO binds=2000 empty=0`).
   `GB_RT tex=316 real=0x0 fmt=0x1908 meta=1280x720`: RT do FBO 5 sem memória.
2. `XX_TEX16=0 XX_S3TC_HALF_MIN=0`: continua 0x0 (não é adiamento). `XX_DIAG_TEX=1`: tex 314–316 `orig=0x8051 real=0x8058` com
   `format=GL_RGB` → RGBA8+RGB = INVALID_OPERATION. Correção em `build.py` (mantém RGB8). Resultado: `real=1280x720 fmt=0x8051`.
   Capturas 10/25 s (`captures/2026-12-07-r36s-fix/`) continuam 0,0,0.
3. `GB_FBO_STATS=3 GB_DIAG_FRAME=700`: todos os draws com **prog=0** (tex0 59/10/58 no FBO 5, n=4/252/8; composição tex0=316).
   `CC_GPA` pedidos: glMatrixMode, glLoadIdentity, glRotatef, glVertexPointer, glColorPointer, glTexCoordPointer,
   glEnable/DisableClientState, glTexEnvf/i, glBindFramebufferEXT, glGenFramebuffersEXT, glFramebufferTexture2DEXT, etc.
   Conclusão: **GL 1.x de função fixa**; o runtime (feito para GameMaker com shaders) não emula. Gunbrella não tem esse caminho.
Observação: `peak-preclip=0` no áudio depois de ~5 s (pode ser silêncio da cena; conferir ao ter imagem).
