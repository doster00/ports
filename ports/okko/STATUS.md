# Estado do projeto — Okko the Exiled

- Atualizado em: 15/12/2026
- Objetivo: jogo aberto pelo menu do dArkOS no RG43H (2 GB) com imagem, som, controle e saves confirmados pelo usuário.
- Origem: GOG `setup_okko_the_exiled_1.1.7_(64bit)_(95919).exe` (Downloads). Extraído com innoextract em
  `D:/Projetos/ports/_extr/okko` (1,7 GB) e copiado para WSL `~/gk/okko/game`. Não distribuir.
- Engine: **Unity 6000.3.26f1 Mono**, Windows x86_64 (D3D11/D3D12), URP 2D, Input System, Cinemachine, ProCamera2D,
  Burst (cai para gerenciado), **FMOD 2.03.11** (constante 0x20311 no FMODUnity.dll; banks Master/Music/SFX/Ambience),
  GOG Galaxy (só SDK, sem DRM), libonigwrap, resonanceaudio. Dados 1,6 GB; StreamingAssets 107 MB.
- Rota: pmunity (`~/gk/portmaster-unity` 0962e170; pmu `~/gk/target-pmu-host/release/pmu`).
  `pmu port check` (saída em `port-check.txt`) → **mono-arm64**, doadores `donor-6000.3.26f1-mono-armv7.apk` e
  `donor-6000.3.26f1-il2cpp-arm64.apk`; config inicial `streaming_assets = "both"`, asmpatch auto (inputsystem-android,
  streaming-assets), shaders d3d11. Plugins ARM: fmodstudio (obrigatório p/ som); libonigwrap/resonanceaudio só se chamados.
- Aparelho: RG43H Pro 2 GB, dArkOS 1.13 nosso. Nada instalado ainda.
- Bloqueio atual (depende do usuário):
  1. Editor Unity **6000.3.26f1** + Android Build Support (+ IL2CPP) no Unity Hub (hoje só há 6000.0.67f1).
  2. **FMOD Engine 2.03.11 Android** (fmod.com, exige conta) para o `post_install`; não redistribuir.
- Próximo: doadores (receita do Raider Kid / `tools/donor/build.sh`), `pmu port new okko`, ganchos FMOD, empacotar,
  setup no RG43H, ler patchlog/log.
- Riscos: setup pede 3–5 GB livres; URP 2D com luzes pode pesar na Mali-G52; 6000.3 é mais nova que o testado (6000.0);
  FMOD 2.03 pode sair por AAudio (armadilha "6000.5+ sem som" em unity-pmunity-pitfalls.md).
- Validação: análise local feita / aparelho, imagem, som, controle, saves: não testados.

## 15/12/2026 tarde — primeira execução no RG43H (<ip-do-console>)
- Doadores 6000.3.26f1 (mono-armv7 + il2cpp-arm64) gerados; `dist/okko.zip` 57 MB, sem dados do jogo/FMOD.
- Setup travava em `read_str out of bounds` (PlayerSettings de 6000.3.26 fora do lzma.tpk). Corrigido com
  `okko-pmu.tpk` (gerado por `scripts/tpk_ps6000326.py`) ativado pelo hook `pre_convert` (PMU_TPK).
- Setup ensaiado no PC (QEMU, `scripts/rerehearse.sh`): conversão 100 s + pacote 47 s, verify OK, 1593 MB.
  Rota usada: player il2cpp arm64-v8a + Mono aarch64 → FMOD precisa ser **arm64-v8a** (hook corrigido, escolhe pela linha do patchlog).
- Envio: pasta do ensaio copiada por tar/ssh (exFAT recusa hardlink: 5 banks copiados à parte, `scripts/fixlinks.sh`)
  + libs FMOD 2.03.11 arm64 em `lib/`.
- `scripts/devtest.sh` 120 s: **60,0 fps** (p99 ~20 ms, 0 travadas), RSS ~640 MB, sem swap, 61 °C.
  Capturas kmsgrab 1024x768 em `experiments/run1/`: título + menu de idiomas corretos (imagem por captura).
- FMOD: libfmodstudio arm64 carregou, 5 banks abertos; som NÃO confirmado (volume 0 no teste). Galaxy ausente (esperado, sem DRM).
- Falta: usuário confirmar imagem, som, controle e saves; jogar além do título; reempacotar o zip com o hook FMOD arm64.

## 15/12/2026 — teste do usuário + tela
- usuário: abre, tem som, controles parecem certos; imagem "na parte de baixo com barra preta em cima".
- Causa: `OptionsControls.ChangeOptionsSetting_Video_Resolution` (opção de PC, índice 0) chama `Screen.SetResolution(1024,576)`;
  no painel 4:3 a janela 16:9 ficava encostada embaixo.
- Correção: `UA_ASPECT=16:9` (port.env no cartão; no `package.sh` via [runtime]). Captura `experiments/run2/s60.png`:
  menu PT-BR centralizado com barras iguais, 60 fps, RSS ~676 MB. Falta usuário confirmar e o zip ser refeito.
