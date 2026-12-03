# Estado do projeto — Core Keeper

- Atualizado em: 01/12/2026
- Objetivo e critério de conclusão: port para o R36S pedido pelo doster00. **Veredito: inviável no R36S**; nada foi construído.
- Origem: GOG `setup_core_keeper_1.3.0.7-5554_(64bit)_(94944).exe` (Downloads). Extraído no WSL em `~/gk/corekeeper/game`
  (innoextract 1.9, 791 MB). Nenhum dado do jogo nesta pasta.
- Backend: Unity **6000.0.59f2 Mono**, Windows x86-64 (D3D11/12), Rewired (DLL), Addressables (284 bundles, 443 MB em
  `StreamingAssets/aa/StandaloneWindows64`), DOTS: `com.unity.entities` 1.x + NetCode + Physics + **Burst**
  (`lib_burst_generated.dll` x86-64, 70 MB). SDKs: Galaxy, Discord, PlayFab/Xbox GDK, Sentry, mod.io, Roslyn/PugMod.
- Último resultado confirmado: `pmu port check` (pmunity 0962e17, pmu host) → `port-check.txt`. Rotas aceitas pelo check:
  `android` (armv7, recomendada), `mono-arm64`, `il2cpp-arm64`. Doador sugerido `donor-6000.0.59f2-mono-armv7.apk` (não gerado).

## Por que é inviável no R36S (RK3326, 4× A35, ~895 MB, Mali-G31)

1. **Entities 1.x só suporta plataformas 64 bits**: a rota `android` armv7 recomendada pelo check não serve. Sobraria
   `mono-arm64` (testada upstream só até o título).
2. **Burst sem código ARM**: todo o ECS (mundo, física, NetCode cliente+servidor local) cai no C# gerenciado do Mono.
   É o caminho mais caro da engine, e no A35 vai ficar várias vezes abaixo de jogável.
3. **RAM**: 727 MB só de dados. A sessão solo roda servidor + cliente no mesmo processo.
   Graveyard Keeper (1,4 GB) já não coube em 1 GB.
4. **Shaders**: o UnityPy/conversor **não abre os 284 bundles Unity 6** (aviso no check: "they stay as they are").
   Os shaders D3D11 dentro deles não seriam traduzidos para GLES, e o mundo/materiais provavelmente ficariam sem imagem.
5. Setup precisaria de ~2–3× 787 MB livres no cartão (menor problema).

## RG43H (2 GB, A53) — também desfavorável, não tentado
Pontos 1, 2 e 4 valem igualmente. Só valeria como experimento de laboratório (`mono-arm64` + doador
`donor-6000.0.59f2-il2cpp-arm64.apk`), depois que o conversor do pmunity abrir bundles do Unity 6.

- Reavaliar se: sair build Android/Switch ARM64 (Burst ARM já compilado), ou pmunity converter bundles Addressables do
  Unity 6 **e** houver medição de CPU do ECS sem Burst em hardware próximo.
- Validação: local (análise) apenas / aparelho: não / visual: não / áudio: não / controle: não / saves: não.
