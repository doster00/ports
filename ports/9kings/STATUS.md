# 9 Kings — estado

Rota: APK Unity 6000.3.8f1 IL2CPP + loader `unity6-gles3` (portgen). Jogo só para estudo, não distribuir.

## 01/12/2026 — teste no RG43H (falta de RAM descartada)

- Aparelho: RG43H 2 GB, dArkOS 1.13, $CONSOLE_IP. Pacote = `9kings-port.zip` de 20/11 sem mudanças.
- APK: `apk-study/9-kings-v1.0.8-mod.apk`, sha256 `5608519184f9…dd308`, 1.0.8 (72). **Não é o mesmo arquivo** do teste no
  R36S (`9-kings-mod_1.0.8-apkvision.apk`, sha256 `1d16194f…3b4d`), mas é a mesma versão e Unity.
- Script: `tests/rg43h/teste1.sh`; logs em `tests/rg43h/`.
- Resultado: setup ok, primeiro quadro em 12,2 s, a 1024x768, e queda ~16 s depois com o **mesmo** SIGSEGV
  `libunity.so+0x6fa5c4` (mesma pilha do R36S, vinda do il2cpp). MemAvailable ficou em ~1,1 GB o tempo todo → **não é
  falta de RAM**. Saída do launch = 124. Nada além do ES apareceu na tela, porque o jogo morreu logo.
- Últimas linhas antes da queda (iguais nos dois aparelhos):
  `RenderGraph is now disabled.` → `Error assigning 2D texture to any texture property '_CameraColorAttachmentA': Dimensions must match`
  → SIGSEGV com x0=0 (ponteiro nulo).
- Hipótese: algo (o jogo ou o URP) troca o RenderGraph para o modo de compatibilidade em tempo de execução; os alvos de
  câmera ficam com a dimensão errada e o Unity acessa uma textura nula. A string "RenderGraph is now " está no
  global-metadata, ou seja, vem do C# do URP/Core RP, não do loader.
- Ruído que não derruba o jogo: Firebase sem entry point, Play Games erro, NullReference em LocalizationFontUpdateEvent.

## Próximo teste
Achar quem chama a troca do RenderGraph (callers de `OnEnableRenderGraphChanged`/`enableRenderCompatibilityMode`
no libil2cpp, Cpp2IL com metadata v39) e decidir entre: neutralizar a troca (DTR_NOOP, se for método void do jogo)
ou mudar o que o loader informa ao Unity (capacidade GLES/SystemInfo) que leva à troca. Uma variável por vez.

## Histórico
- 20/11/2026, R36S (640x480 e 576x432): mesma queda; RSS 700–750 MB, MemAvailable ~125 MB. Logs em `tests/r36s/`.
