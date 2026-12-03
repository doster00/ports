# Estado do projeto

- Atualizado em: 02/12/2026
- Situação: **só analisado, PARADO pelo doster00** (prioridade foi para o RE HD). Nada construído nem testado no console.
- Origem dos dados: repack em `C:/Users/usuario/Downloads/Nine Sols (2024)/Nine Sols` (crack RUNE, `steam_emu.ini`).
  Só estudo; nunca distribuir. Steam vira stub do pmunity (sem loja), não precisa do crack.
- Engine: Unity **2022.3.62f3** Mono .NET 4.x, Windows x86-64, D3D11, Built-in RP (sem URP/HDRP), build comprimido
  (`data.unity3d` 2,7 GB LZ4). Dados 6,2 GB: StreamingAssets 3,3 GB (Wwise 2,2 GB, Addressables 1,1 GB).
- `pmu port check` (pmu host `~/gk/target-pmu-host/release/pmu`, pmunity 0962e17) → `port-check.txt`:
  rota recomendada **mono-arm64** (a `android` armv7 consta como removida nesse pmu); il2cpp-arm64 também aceita; box64 não (sem build Linux).
  Doador mono-armv7 da mesma versão já existe em `../infinitevania/donors/`; faltaria o il2cpp-arm64 se a rota exigir.

## Riscos medidos

1. **Memória (maior risco)**: `pmu unpack` (`scripts/unpack-measure.sh`) passou de **13 GB** desempacotados e ainda estava
   em `level27` quando foi interrompido (sharedassets*.resS de ~95 MB por cena). Mesmo com ASTC 4x4 (¼ do RGBA32) é muito
   para 2 GB (RG43H). Infinitevania tinha 2,7 GB e 2,8 GB de texturas e coube; aqui é várias vezes isso. Contagem de
   texturas por formato NÃO foi feita (port check pós-unpack não chegou a rodar). Espelho em `~/gk/ninesols-mirror` apagado.
2. **Som**: Wwise 2022.1.16 com 203 bancos **versão 145**; o player do ua_host só lê 128 → mudo. Som só com
   `libAkSoundEngine.so` Android 2022.1.x (SDK Wwise, conta Audiokinetic) ou backend `UA_WWISE_BACKEND` próprio.
3. **Obi (corda)**: `libOni.dll` sem ARM. `Obi.dll` tem `BurstBackend`/`BurstSolver` além do Oni; não verificado qual
   backend os solvers usam (campo `m_Backend` nas cenas). Se for Oni → DllNotFound nas cenas com corda.
4. Burst (`lib_burst_generated.dll` 1 MB) cai para código gerenciado: pouco uso, risco baixo.
5. Controles: InControl → `UA_PAD_NAME="Xbox Wireless Controller"`; câmera/mapa só no analógico direito (RG43H tem).
   Xbox GDK, XInput, InControlNative sem ARM (provavelmente não chamados no caminho Steam).

## Próximo (se retomar)

- Terminar `scripts/unpack-measure.sh` (precisa ~15–20 GB livres no WSL) e ler texturas por formato no
  `port-check-unpacked.txt`; decidir se ASTC + `scale` cabe em 2 GB.
- Ler `m_Backend` dos ObiSolver nas cenas com UnityPy.
- Validação: local / aparelho / visual / áudio / controle / saves — nenhuma feita.
