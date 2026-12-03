# Animal Well (Switch) no RG43H — guia de retomada

Estado em 01/12/2026: o jogo roda no RG43H com imagem, som e lançador no menu Ports, a ~20 fps. O resumo fica no [STATUS.md](../STATUS.md)
e as medições com evidência no [diário do experimento](../experiments/2026-12-01-droidplay-linux.md). Este guia diz **onde está cada coisa**,
**como reconstruir do zero** e **o que vem depois**.

## 1. Como funciona (em uma figura)

```
NSP (base + v655360) ──prod.keys──► ExeFS (main, sdk, main.npdm)        [PC/WSL: nx_extract]
  main/sdk ──patch_nso.py (alvo android: slots por x18)──► patched/        [PC/WSL]
  main ──shader_split.py + spv_build.py (dmsh_xlate)──► spv/ (46 SPIR-V)    [PC/WSL]
RG43H: dmhost (DroidPlay Core + src/dmlinux) carrega patched/, roda o código ARM64 do jogo nativo,
       troca o Horizon pelo host, NVN → Vulkan (gfx_vk.c) → VK_KHR_display; áudio → ALSA; controle ← evdev
```

## 2. Onde está cada coisa

| O quê | Onde |
|---|---|
| Camada Linux do runtime (código nosso) | `src/dmlinux/`: `front_linux.c` (painel, apresentação, controle), `coreaudio_alsa.c` (som), `linux_stubs.c` (vídeo/AudioConverter ausentes), `gen-compat.sh` (cabeçalhos do Android ajustados para glibc), `apply-patches.py` (3 ajustes no DroidPlay), `compat/android/*.h`, `tools/vkpipe.c` (reprodutor de pipeline) |
| Ajustes no DroidPlay (`apply-patches.py`) | 1) saída de thread sem `pthread_exit` (glibc desenrola e cai); 2) instância com `VK_KHR_display`; 3) `DM_SPV_DUMP` (diagnóstico) |
| Scripts do WSL | `scripts/wsl/` — ver a ordem na seção 3 |
| Scripts do console | `scripts/aw-switch-vk.sh` (teste com captura, para/religa o ES), `scripts/aw-switch-null.sh` (sem imagem), `scripts/evcaps.py`, `scripts/rgba2png.py` |
| Lançador do port | `port/Animal Well.sh` + `port/animalwell/{run.sh,LEIA-ME.txt}` |
| Ferramenta comum de triagem | `D:/Projetos/claude/tools/switch/swpkg.py` (nsp / exefs / nso; não decifra) |
| Base de conhecimento | `port-knowledge/entries/switch-nso-nativo.md`, `mali-nulldescriptor-texturesize.md` |
| Dados do jogo (NÃO distribuir) | NSPs em `C:\Users\usuario\Downloads\Animal Well [NSP]`; ExeFS em `gamedata/switch/v655360/`; `build/aw-port-com-dados.tgz`, `build/aw-spv.tgz`, `build/aw-switch-pkg.tgz` |
| WSL (`Ubuntu-26.04`) | `~/sw/droidplay-core` (clone parcial, sparse), `~/sw/venv-dm` (lz4, capstone), `~/.dotnet` (.NET 8 e 10), `~/sw/keys/prod.keys` (600), `~/sw/nx_extract`, saídas `~/sw/{dmvk,aw-patched,aw-spv,aw-port}`; sysroot trixie em `/tmp/ts-sysroot/root` (**some ao reiniciar o WSL**: recriar como no projeto da rota PC) |
| RG43H | port em `/roms/ports/animalwell` + `Animal Well.sh`; testes em `~/aw-switch` (dmhost-vk, patched, spv, logs, capturas), autoteste em `~/dmtest`, reprodutor em `~/vkpipe`, `~/evcaps.py` |

## 2b. Retomar o desempenho (estado em 01/12/2026, noite)

Ler primeiro, no diário, as seções "Desempenho: diagnóstico", "Micro-benchmark e barreira estreita" e "Mais testes de desempenho e o método da NextOS"
(esta tem "Onde paramos"). Ferramentas: `scripts/perf-ab.sh "<rótulo>" VAR=valor` (rodada de 50 s), `scripts/perf-sample.sh`, `touch ~/aw-switch/prof_now`
(perfil por passe), `src/dmlinux/tools/vkpasses.c` (micro-benchmark de passes), `scripts/rgba-diff.py`, `scripts/dump-diff.py`.
Variáveis novas: `DM_VK_NARROW_PASS=0|1|2|3` (padrão 0), `DM_FRONT_PRESENT`, `DM_FRONT_EARLY_UNLOCK`, `DM_SPV_DUMP`. Avaliação dos ports NextOS: `docs/NEXTOS-AVALIACAO.md`.
**02/12/2026:** fontes GPL3 do runtime NextOS (vieram no zip do 20XX) lidas em [NEXTOS-FONTES-20XX.md](NEXTOS-FONTES-20XX.md). O runtime deles achou
**31 passes só de clear por quadro** no Animal Well (25 ms numa Mali-450) e corta iterações Jacobi/bloom. Próximo teste: contar passes sem draw
num dump nosso (seção 8, item 1 do estudo).

## 3. Reconstruir do zero (ordem)

Todos os scripts do WSL rodam com `MSYS_NO_PATHCONV=1 wsl.exe -d Ubuntu-26.04 -- bash /mnt/d/Projetos/ports/animal-well/scripts/wsl/<script>`.

1. `clone-droidplay.sh` + `droidplay-sparse.sh` + `droidplay-sparse2.sh` — clone parcial no commit `f9c4792` (o clone inteiro é lento demais).
   Depois do sparse inicial também foram acrescentados: `dm/android/tests/`, `dm/android/tools/`, `dm/android/shaders/`, `dm/gfx/`,
   `dm/games/*.py`, `dm/third_party/libadrenotools/include/`, `docs/agents/` (os scripts fazem `git sparse-checkout add` do que usam).
2. `dotnet-nxextract.sh` — .NET 10 em `~/.dotnet` + build do `nx_extract`.
3. `extract-aw.sh` — copia o `prod.keys` da área de trabalho para `~/sw/keys` e extrai o ExeFS da 1.0.10 para `gamedata/switch/v655360/`.
   Conferir: `python D:/Projetos/claude/tools/switch/swpkg.py exefs gamedata/switch/v655360/ExeFS` (build-ids da seção STATUS).
4. `selftest-build.sh` (cria `~/sw/venv-dm`) e `patch-aw.sh` — módulos reescritos em `~/sw/aw-patched`.
5. `shaders-aw.sh` — 46 SPIR-V em `~/sw/aw-spv` (`spv-inline.sh`, `spv-variant.sh`, `spv-restore.sh` foram diagnósticos; não são necessários).
6. `build-vk.sh` — `dmhost` com Vulkan, front Linux e ALSA em `~/sw/dmvk/dmhost` (`build-dmhost.sh` faz a versão sem imagem).
7. `port-pack.sh` — monta `~/sw/aw-port` e `build/aw-port-com-dados.tgz`; instalar com
   `cat build/aw-port-com-dados.tgz | ssh ark@<ip> 'rm -rf /roms/ports/animalwell; tar xzf - -C /roms/ports'`.

Testar: pelo menu Ports, ou por SSH `bash ~/aw-switch/aw-switch-vk.sh game 40 "15 25 35"` (capturas `shot-game-*.rgba` → `scripts/rgba2png.py <arq> 1024 768`).
Encerrar uma execução do lançador: `sudo systemctl stop animalwell-1000` (o processo aparece como "0x1001 main thr"; `pkill -x dmhost` não acha).

## 4. Armadilhas já resolvidas (não repetir)

- glibc `pthread_exit` → `_Unwind_ForcedUnwind` atravessa quadros do guest → SIGSEGV em libgcc_s. Resolvido no patch 1.
- Compilar com `-D__ANDROID__` (é o caminho dos slots por x18), `-march=armv8-a` (A53 sem LSE), runtime do gcc 14 (`--gcc-install-dir`).
- Só uma instância Vulkan pode pegar o painel: a do replay; o front usa a mesma (não criar outra).
- `nullDescriptor` + `textureSize` derruba o compilador da libmali → `DM_VK_POOL=0`. Descartados: filtro bilinear, inline da função auxiliar.
- Áudio: o host só consome quanta inteiros de 5 ms; render em blocos de 240 quadros. Sem `DM_AUDIO=1` o host usa saída muda.
- Controle do RG43H: `BTN_EAST` (305) é o botão da direita e `BTN_SOUTH` (304) o de baixo; a leitura do gamecontrollerdb tinha invertido.
- ffmpeg do console não tem encoder PNG: capturar `rawvideo rgba` e converter no PC.

## 5. Próximos passos

1. **Teste do doster00 pelo menu (01/12): imagem, som e Select+Start ok; ~15 fps percebidos.** A/B e X/Y vinham trocados: corrigido (dmhost be18e81f,
   305=A direita, 304=B baixo, 307=X cima, 308=Y esquerda); falta reconfirmar.
2. **Desempenho — diagnóstico de 01/12 no diário (seção "Desempenho: diagnóstico"): GPU 48 ms/quadro sem depender de relógio de GPU, memória nem
   shader → custo fixo por passe (~60 passes); próximo = micro-benchmark do padrão do replay vs. ideal. Meta do doster00: chegar ao R36S (como a NextOS).**
   Antes: Medir antes de mexer: CPU por thread (jogo × "NVN queue replay" × apresentação),
   tempo de GPU, GPU a 1 GHz (`perfoc on` do nosso 1.13), governador; opções do replay (`DM_VK_*`, `docs/env_switches.tsv` do DroidPlay);
   custo do blit/apresentação no front; render a 1280x720 vs. o painel 1024x768 (`DM_RENDER_SCALE`/modo portátil). Ver `.claude/skills/ports/references/performance.md`.
3. Distribuição (seção 6).
4. Menores: vídeos (o jogo não mostrou nenhum até agora), `front_text_input`/applet de controle, gravar e recarregar save (não verificado).

## 6. Plano de distribuição

Ver também [NEXTOS-AVALIACAO.md](NEXTOS-AVALIACAO.md): os ports Switch da NextOS já fazem esse preparo no aparelho (e o runtime deles tem código de Animal Well). (combinado: depois do desempenho)

Ideia do doster00: o usuário põe `prod.keys` + os NSPs e o port faz o resto. Viável, no console:

| Passo do `setup.sh` (primeira execução) | Ferramenta no console |
|---|---|
| Extrair ExeFS do NCA de programa da atualização | hactool aarch64 (o Animal Well não tem RomFS, então o limite de BKTR do hactool não pega) ou `nx_extract` publicado para linux-arm64 |
| Conferir a versão (build-ids) e recusar outra | `swpkg.py` |
| Reescrever `main`/`sdk` | `patch_nso.py` + wheels aarch64 de `lz4` e `capstone` vendorizadas |
| Traduzir os 46 shaders | `shader_split.py` + `spv_build.py` + `dmsh_xlate` publicado self-contained para linux-arm64 |
| Limpar intermediários | — |

- Tamanho estimado do pacote: 100–150 MB (quase todo o .NET). Alternativa: a mesma etapa como script de PC e o pacote do console fica pequeno.
- Condições: o pacote não traz chaves, NSP, `patched/` nem `spv/`; o LEIA-ME exige `prod.keys` extraído do próprio Switch (o port não tem como
  verificar a origem, como qualquer emulador). Conferir licenças antes de publicar (DroidPlay Core/Ryujinx MIT, hactool ISC, lz4/capstone BSD, LibHac).
  Crédito do port: doster00. Só a versão 1.0.10 é aceita.
- Antes de publicar: separar `src/dmlinux` como patch/fork do DroidPlay Core (com a licença MIT e o commit de origem) no repositório `doster00/ports`.
