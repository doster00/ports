# Battle Chasers: Nightwar — estado

- Objetivo: jogável no R36S (imagem, som, controle, saves) a partir do APK do jogador.
- APK: `<Downloads>/com.hg.bcnw_1.0.39-APK_Award.apk`, sha256 `f2aba77a…f8b6`, 1,94 GB. Repack "APK_Award"
  da versão **Crunchyroll Game Vault** (`com.crunchyroll.gv.battlechasers.game`, 1.0.39). Só estudo, nunca distribuir.
- Engine: Unity **2021.3.43f1 IL2CPP arm64**, Wwise (libAkSoundEngine, OpenSL), AVPro (vídeo), GLES 3.1+AEP no manifesto.
- Asset pack (PAD) guardado pelo repack em `assets/cr.txt` (zip STORED com `files/assetpacks/AssetPack{0,1}/54/54/assets/...`).

## Atenção: proteção
O código do jogo tem `CrunchyrollLoginFlow`, `crunchyrollLoginSuccess`, `FetchEntitlements`, `HasSkuEntitlement` e o
`credentialsprovider` do app Crunchyroll. `classes2.dex` tem data 1 dia depois do resto (provável alteração do repack).
Regra da base (como Hades/Netflix): **não** fingir login/assinatura. Se o jogo parar no login, o port para aí.

## Rota
Mesma do DREDGE `port-smq` (loader NextOS `unity6-gles3` com pacote trocado por `licenses/patch-package.py`,
adaptador dtr, runtime glibc próprio). Pasta no PC `port/`; no cartão `/roms/ports/battlechasers` + `Battle Chasers.sh`.
- `setup.py` adaptado (`.orig` ao lado): pacote novo + achata o asset pack aninhado (`cr.txt`) em `assets/`.
  Testado no PC: 156 arquivos do pack, assets 1,8 GB, ok em 59 s.
- `launch.sh` (`.orig` ao lado): sem DTR_NOOP/burst do DREDGE. Marcador `lowmem` ligado (R36S).
- Loader `unity6-gles3` sha256 `a65329cd452861a98eb4732db8927f0bd23467ebeca033c7edac2476c0f3b2bb`.
- Teste: `scripts/bc-test.sh <s> <rótulo> [VAR=..]` (copiar para `/tmp` do console; mantém volume 0).

## Diário
- 06/12: análise, port gerado, enviado ao R36S (`ark@${CONSOLE_IP}`, dArkOS, 895 MB). Volume do console mantido em 0.
- 06/12 t1: abre, 30 fps, tela preta: `EntryPointNotFoundException Platform_initFramework` em `CoreFrameworkNative`
  (framework HandyGames, chamado por `MobileBootstrap.Init`).
- 06/12 t2: `DTR_LOAD_LIBS=libCoreFrameworkNative.so` → SIGSEGV em `jniGetEnv` (JavaVM nulo: JNI_OnLoad não chamado).
- 06/12 t3: + `DTR_JNI_ONLOAD=libCoreFrameworkNative.so` → `CoreFramework Init Complete`, `[IAPManager] Initialized`,
  `GameStarted {"subscriptionTier": "unknown"}` e a **tela da Crunchyroll** fica parada (captura
  `captures/t3/shot_05580.png`), 30 fps, RSS ~220 MB, 3 min sem progresso. t4 (JNI log) não mostra mais nada.
  As duas variáveis agora são padrão no `launch.sh` (PC e cartão).

## Estado: PARADO na checagem de assinatura Crunchyroll (06/12/2026)
Esta é a edição Crunchyroll Game Vault: o jogo só segue com conta Crunchyroll com assinatura (login via app
Crunchyroll / `credentialsprovider`). Passar daqui exigiria fingir login/assinatura → **não feito** (regra da base).
Port no cartão do R36S: `/roms/ports/battlechasers` (setup feito, ~3,6 GB com o APK) + `Battle Chasers.sh`.
Ao sair, ES religado e volume 0.

### Saídas legítimas
1. **APK da edição HandyGames original (paga, `com.hg.bcnw` na Play)** da compra do usuário: mesma engine; trocar
   `PACKAGE` no `setup.py` e o pacote do loader (`patch-package.py`), reaproveitando tudo daqui.
2. Versão de PC (Steam/GOG; tem build Linux, Unity): rota pmunity. Precisa conferir versão/Mono.

## Versão PC GOG (06/12/2026)
- Instalador: `Downloads/setup_battle_chasers_nightwar_v.24037_(25202)` (.exe + -1.bin 3,85 GB). Extraído em WSL `~/bc/game` (4,0 GB).
  Atenção: com o download ainda em andamento o innoextract dá "zlib error: iostream error" (o arquivo estava em uso).
- Engine: **Unity 5.5.3p1 Mono .NET 3.5**, só Windows x86-64 (D3D11), Wwise 2016.2 (bancos v120), AVProVideo, Rewired, PlayMaker.
- `pmu port check` (pmunity 0962e170, `PMUNITY_REPO=~/gk/portmaster-unity ~/gk/target-pmu-host/release/pmu`):
  saída em `experiments/port-check-gog-pc.txt`. Scripts: `scripts/bcx.sh` (extrai + check), `scripts/bcc.sh` (só check). **Nenhuma rota**:
  - android (armv7): conversor só aceita 5.6–6000.6, e a rota armhf saiu do upstream (tag `last-armhf`);
  - mono-arm64 / il2cpp-arm64: players arm64 começam em 2017.4; Mono 2.6 do 5.5 não gera código ARM64;
  - box64: exige build Linux do jogo.
- Som também ficaria mudo (Wwise v120; o player do pmunity lê só v128).
- **Veredito: inviável no R36S com o build Windows.** Única abertura: build **Linux** do GOG (se a conta tiver) →
  rota box64 do pmunity; mesmo assim Unity 5.5 x86-64 no R36S (1 GB) sob box64 é muito provavelmente lento demais.
