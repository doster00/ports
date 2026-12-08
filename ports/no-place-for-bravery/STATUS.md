# No Place for Bravery — estado

## 08/12/2026 — PARADO: verificação Play Integrity (online) fecha o jogo
- PC (GOG 1.35.12, Downloads): Unity 2022.3.5f1 IL2CPP só Windows → sem rota.
- APK `No-Place-for-Bravery-v1.36.9-full-apkvision.apk` (repack APKVision, só estudo), sha256 28c56cb9…6466,
  Unity 6000.0.62f1 IL2CPP arm64, dados no APK. `apkport plan --device rk3326` = ready (avisos repack/CHECK_LICENSE).
- Gerado com `portgen new … --targets r36s --fps 30` em `gen/No Place for Bravery/port` (loader unity6-gles3).
- R36S <IP do console>, dArkOS: setup ok (688 MB). Aberto pelo menu com `lowmem` + `shots`:
  quadros 1–34, "RenderGraph is now disabled" sem queda (≠ 9 Kings), RSS ~235 MB, ~450 MB livres.
  Depois `NullReferenceException: Play Core returned null IntegrityManager` em
  `PlayIntegrityManager.RequestIntegrityTokenCo` e "Unity requested render-loop stop at frame 34" → volta ao ES.
- Metadata: `PlayIntegrityManager` tem `RequestIntegrityTokenCo`, `SendTokenToBackend`, `VerifyToken`: checagem
  online de integridade/licença. **Não contornar** (regra da base). Nenhuma imagem do jogo vista.
- No cartão: `/roms/ports/noplaceforbravery` (+ APK, 611 MB) e `No Place for Bravery.sh`; marcadores lowmem/shots.

## Próximo
Só com uma versão sem Play Integrity (build Linux/Android sem essa checagem) ou dump do Switch (rota DroidPlay).

## 08/12/2026 — rota Switch (DroidPlay NVN→Vulkan) no R36S — PARADO a pedido do usuário
- Dump: `Downloads/No Place for Bravery [NSZ]` (v0 + v196608 = 1.0.3) → `gamedata/switch` (`scripts/wsl/preparar-switch.sh`). Unity **2020.3.33f1** IL2CPP, NVN.
  Build-ids: main c6594dca…, sdk 3644a676…, subsdk0 d0f13015…. Perfil `profiles/0100410016E82000/game.tsv` (memória copiada do Chained Echoes).
- Shaders: `scripts/wsl/shaders.sh` → 6.565 traduzidos, 0 falhas (`build/nvn/spv`, 206 MB; derivado do jogo, não distribuir).
- Host: `scripts/wsl/build-nvn.sh` (ce-patches + tl-patches + `src/dmpatch/npfb-patches.py`). Hosts: 36fbbd04 (base) → 168b340d (x18 após
  localtime/LOG em hle_time.c: corrigiu SIGSEGV sdk+0xe2d64c com x18=0x7d) → cafb0914 (DM_TEX_HALF_MIN) → **dc691d9e** (+ DM_TEX_DROP, no cartão).
- No cartão: `/roms/ports/npfb/{bin,nvn,romfs,spv}`, teste `r36s-boot.sh <s>` (GF=1, ZX=, DM_EXTRA=; original em `.before-gf`).
- **Imagem**: logos de abertura (BRDE/FSA/Ancine) corretos por captura `DM_NVN_SHOT` (`captures/r36s-boot1/t600.png`). Nada além disso visto.
- Memória (o muro): GPU ~330 MB + heap do guest ~585 MB (zram 1,7:1). Sem GF: OOM aos ~65–75 s. DM_OPMODE=0 põe alvos em 1280x720 mas não basta.
  GF=1 sobrevive 240 s mas grava ~7 MB/s no cartão e anda devagar → não é solução.
  Com DM_TEX_HALF_MIN=1048576 + DM_TEX_DROP=1 + ZX=1024: **sobreviveu 240 s sem OOM** (avail ~30 MB, zram 720/322), mas só 4 texturas reduzidas e
  37 MB devolvidos; o jogo parece parado após os logos (só a captura 900 saiu) — não verificado por quê.
- Texturas: 2,2 GB de RGBA32 sem compressão (1.433), personagens até 3840x3840 (`experiments/texcensus.tsv`, `scripts/texcensus.py`, venv `.venv-unity` com UnityPy).
- Próximo: ver por que o jogo não passa dos logos no teste dc691d9e (log `~/npfb-test/run.log`); medir de onde vem o heap restante do guest.
