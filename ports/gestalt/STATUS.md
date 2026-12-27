# Estado do projeto — Gestalt: Steam & Cinder

- Atualizado em: 14/12/2026
- Objetivo: avaliar rota **sem emulação** para o RG43H: recompilação estática do código IL2CPP x86 → armv7, `libil2cpp`
  2021.3.29f1 compilada do fonte, `libunity.so` Android armv7 oficial da mesma versão por loader Android, assets convertidos.
  Critério da fase 1 (esta): medir o tamanho do problema. Feito.
- Origem: Steam app 1231990, build 15836041, `C:/Program Files (x86)/Steam/steamapps/common/Gestalt` (3,1 GB).
  `GameAssembly.dll` sha256 `aa494310…e164c9`; `global-metadata.dat` sha256 `f06351fb…bb7ebf`.
- Engine: Unity **2021.3.29f1**, IL2CPP **Windows x86 32 bits**, metadados v29. Pipeline **Built-in + PostProcessing v2**
  (a string "Universal" nos metadados não é URP em uso). Rewired, Facepunch.Steamworks, NodeCanvas (ParadoxNotion), Odin, DOTween, TMP.
- Aparelho: nenhum teste ainda.

## Medição 14/12/2026 (scripts em `experiments/`, saídas `codigo.json`, `assets.json`, dump em `experiments/dump/`)

Código (`medir_codigo.py`, Il2CppDumper v6.7.46 com `DOTNET_ROLL_FORWARD=Major`):
- Seção `il2cpp` = **27,98 MB só de código gerado** (95.034 funções, ~8,1 M instruções úteis). `.text` (2,3 MB) = runtime + CRT
  → separação pronta: traduz-se só a seção `il2cpp`; o runtime vem do fonte (`Editor/Data/il2cpp/libil2cpp`).
- Chamadas diretas 962 mil, indiretas 86 mil (tabelas de vtable/método, conhecidas pelos metadados).
- Funções com tabela de salto (`jmp` indireto): 1.532 (1,6 %). Com SEH (`fs:`, try/catch/finally MSVC): **5.809 (6,1 %)**.
  Com x87: 4.116 (4,3 %; hipótese: retorno float/double em ST0 do cdecl — não conferido). Atômicas: ~4 mil instruções.
- Ligação com o motor: **2.728 icalls** `UnityEngine.*` (resolvidas por nome) + 236 exportações `il2cpp_*`.
- Importações do Windows (kernel32, ws2_32, ole32, baselib…) são todas do runtime → somem com a libil2cpp do fonte.
- Por assembly (KB de código): mscorlib 6223, Assembly-CSharp-firstpass 3533, Rewired_Core 2694, Assembly-CSharp 2584,
  ParadoxNotion 2103, UIElements 1458, System.Xml 1446, System 947, Sirenix 768+158, TMP 593, Rewired_Windows 563.

Assets (`medir_assets.py`, UnityPy 1.25.4):
- Texturas 2.531 = 1.605 MB em disco: **RGBA32 1.446 MB (2.007)**, DXT5 76 MB (364), Alpha8 70 MB (92, atlas de fonte),
  RGB24 10 MB, DXT1 2,5 MB. Só ~80 MB em BC precisam de conversão (Mali sem BC). Nenhuma textura legível pela CPU.
- RAM de textura (GPU) por cena: sharedassets0 72 MB (fontes CJK 4 atlas 4096² Alpha8) + sharedassets2 216 MB (retratos/jogador)
  + cena; pior cena = sharedassets173 (chefe cKnight) **331 MB** → pico ~620 MB só de textura se 0 e 2 ficam residentes (a confirmar).
  Alívio previsto: meia resolução (tela 1024x768) = ¼; ou ASTC/ETC2; remover atlas CJK se não usar.
- Shaders: **85, só d3d11**, 14 MB de programas (PostProcessing Uber = 11 MB). ~70 têm fonte pública (Built-in, PPv2, TMP,
  UI Extensions, ProCamera2D, Graphy, Legacy/Mobile Particles). Sem fonte: AllIn1SpriteShader (4), Shader Weaver (2),
  SmartLighting2D (2), Custom/SubTextureShader, Effects/WaveEffect, MagnifyingGlass, ColliderView (2) → DXBC→GLSL ES.
- Áudio: 778 clips, Vorbis (fmt1) 242 MB / 3,3 h + PCM 22 MB; Unity Android toca Vorbis.
- Cenas pesadas em UI: ~10 mil GameObjects e ~12 mil MonoBehaviours por cena (level5) → custo de CPU na carga do A53.

## pmunity upstream (consultado 14/12/2026, origin a2db69f, +778 commits sobre nossa cópia 0962e17)

- Sem rota para IL2CPP só Windows (README). Steam appdetails: Gestalt só `windows` (sem mac/linux) → a **rota Mach-O**
  (GameAssembly arm64 de build macOS universal no lugar do libil2cpp.so, `docs/macho-route.md`, Dave the Diver, "not run yet")
  **não se aplica**, mas valida a arquitetura: libunity Android da mesma versão + GameAssembly de fora fazendo papel de libil2cpp.
- Reaproveitável: `pmu` busca por HTTP range, sem instalar o Unity, o fonte da libil2cpp (`Editor/Data/il2cpp`), o player
  IL2CPP Android (`pmu player fetch --backend il2cpp`) e o NDK (`docs/il2cpp.md`) → o usuário não precisa instalar o Unity.
- 32 bits: upstream removeu armhf em 28/11 (tag `last-armhf`); o loader armv7 (`ua_host`) e doadores "IL2CPP ARMv7"
  (Gungeon 47 fps) só existem nessa tag. Nosso código traduzido tem ponteiros de 32 bits → precisa do player armv7 → usar a tag.
- Stub de steam_api do runtime serve para trocar Steam por "sem loja". Rewired: o código compilado é o de Windows; com o player
  Android o Rewired pode não achar backend → risco a testar.

## Teste 1: box86 + Wine x86 no RG43H (14/12/2026, parado a pedido do usuário)

- Montagem: box86 0.3.9 bb716a2 (deb rpi3arm64 do Pi-Apps) + Wine 9.0 x86 Kron4ek em `/home/ark/gs` (ext4); jogo em
  `/roms/ports/gestalt-test/game/Gestalt` (cópia de estudo, 3.123 MB); scripts `experiments/box86-teste/gs-{env,test,run}.sh`;
  prefixo win32 criado em 86 s; `Graphics=null`; jogo com `-batchmode -nographics` (sem `-batchmode` para na mensagem "-nographics requires -batchmode").
- Gráficos sob box86 são inviáveis no RG43H: libMali armhf (g13p0) sem Vulkan e sem GL de PC; ICD Vulkan só aarch64.
- Resultado: Unity 2021.3.29f1 carrega UnityPlayer/GameAssembly e **cai aos ~20 s em `il2cpp_init`** (RSS 206 MB), na alocação
  rápida da Boehm GC (RVA 0x203c35, `GC_size_map`/lista livre com valor lixo). Determinístico: igual com `BOX86_DYNAREC_STRONGMEM=1` (t3);
  sem LAA (cópia `Gestalt-nolaa.exe`, t5) o endereço ruim muda junto com a base → relativo ao módulo, **LAA descartado**.
- Pendente (t6 não concluído): `BOX86_DYNAREC=0` separa defeito do dynarec × Wine/ambiente.
- No cartão ficaram `Gestalt-nolaa.exe` (cópia de teste) e a pasta `gestalt-test`; `Gestalt.exe` original restaurado (sha256 começa eb1ec1ca).

## Bloqueio / riscos

- Tradução x86→ARM de 28 MB: SEH do MSVC (6 %), varredura de pilha pela GC, tabelas de salto, convenções cdecl/thiscall/fastcall.
- Unity 2021.3.29f1: fonte da `libil2cpp` e `libunity.so` armv7 vêm pelo `pmu` (HTTP range), sem instalar o Unity.
- RG43H dArkOS é aarch64: confirmar userland armhf (loader armv7) ou decidir alvo arm64 com ponteiros de 32 bits (mais difícil).

## Próximo teste

1. Prova de conceito pequena: traduzir 1 método simples + 1 com try/catch + 1 com tabela de salto e comparar saída com o original (no PC, x86 nativo vs traduzido).
2. Conferir no RG43H: `ls /lib/arm-linux-gnueabihf` (userland armhf).
3. Com o `pmu` (tag `last-armhf` para armv7): baixar libil2cpp e player e confirmar que `libil2cpp` 2021.3.29f1 do Editor compila para armv7 e aceita os metadados v29 deste jogo.

- Validação: local (medição) / aparelho: nenhum.
