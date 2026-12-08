# Estado do projeto

- Atualizado em: 06/12/2026 (noite). Teste 1 no R36S: abre, ~10–16 fps, morre em ~110 s (swap esgotado + SIGSEGV em libfmod).
- Objetivo: BALL x PIT jogável no R36S (imagem, som, controle, saves) com o APK do jogador em `ballxpit/`.
- Rota: APK Unity 6000.0.62f1 IL2CPP arm64 + loader `unity6-gles3` (portgen), molde `unity`, 30 fps.

## Decisão sobre PairIP (usuário, 06/12/2026)
Distribuímos só a estrutura do port; o APK é de quem o fornece. Se o APK do jogador tem ou não PairIP, ou veio com a
proteção removida, é responsabilidade de quem fez. O port não contém código que contorne proteção.
Este APK de estudo (repack APKVISION) traz `Pairip removed by geokar's tool` em `libunity.so`/`libil2cpp.so`.
O `portgen` passou a tratar PairIP como aviso (cópia anterior: `portgen/portgen.py.before-pairip-aviso`).

## Gerado
- `BALL x PIT/port/` (`BALL x PIT.sh` + `ballxpit/`), respostas em `BALL x PIT/portgen.json`.
- `dist/ballxpit-port.zip`: 312 arquivos, 3,6 MB, SHA-256 `564db75b2b182a6e5bf97b176538a5d34d7532dbda0d70842da1717b6d999a55`.
  Sem APK, .so do jogo, metadata, .bank ou bundles (conferido por `scripts/check-port.sh`).
- `unity6-gles3` SHA-256 `dd3933f9…cf1a6` (pacote `com.devolverdigital.ballxpit` gravado);
  `libdtr-adapter.so` SHA-256 `ece5831b…452d9`.
- LEIA-ME: nome do repack trocado por "o APK do jogo (qualquer .apk)" e aviso de ~1,3 GB livres na primeira abertura.

## Validação local (06/12)
- `portgen check` ok; `bash -n` ok nos 6 scripts; `py_compile` ok; ELFs aarch64; `testzip` ok.
- APK: SHA-256 `ddbc433bb61321aafcc07d95dfa39c1aad7b411c696d0b6295e5a528a295be29`, 1.308 (308), metadata v31 sem cifra,
  dados no próprio APK (553 MB), FMOD/Burst/Resonance/Swappy. Libs nativas só dependem de bibliotecas Android comuns.
- Relatórios: `experiments/apkport-analyze.json`, `apkport-plan-rk3326.json`, `portgen-inspect.json`, `2026-12-06-analise-apk.md`.

## Riscos conhecidos (não testados)
- 9 Kings (Unity 6000.3, mesmo loader) cai com SIGSEGV em libunity após "RenderGraph is now disabled" no R36S e no RG43H.
  Se aparecer a mesma linha aqui, é o mesmo problema (ver `ports/9kings/STATUS.md`).
- RAM: R36S tem ~895 MB úteis; 9 Kings usava RSS 700–750 MB. Se morrer por memória: `--zram 900` no portgen ou marcador `lowmem`.
- Play Games/Billing/Firebase: se travar em carregamento repetindo exceção, usar `DTR_NOOP` (como no DREDGE). Licença: se parar em verificação, parar.
- FMOD: som não verificado.

## Teste 1 no R36S (06/12/2026, <IP do console>, LIMIT=1200) — FALHOU em ~110 s
Logs: `experiments/2026-12-06-r36s-teste1/`. APK no cartão com SHA-256 conferido.
- Setup ok: extraiu 666 MB, loader unity6-gles3 escolhido.
- Primeiro quadro em 3,7 s; Unity "FPS: 30"; medido 16,6 fps (quadros 1–300) e 9,6 fps (300–600).
- Sem a queda RenderGraph do 9 Kings. "Awaiting authentication..." repete o tempo todo (Play Games), sem travar.
- **Memória esgotada:** RSS ~600 MB + 410 MB em swap, SwapFree=0, MemAvailable ~60 MB nos últimos 25 s.
- Fim: SIGSEGV na thread UnityMain dentro de `libfmod.so+0x8f2c8` (endereço 0x38, ponteiro nulo), chamado de il2cpp;
  exit-code 2. Hipótese principal: alocação falhou por falta de memória (FMOD carregando banco) → nulo. Não provado.
- Capturas `shots` 180/540 totalmente pretas (pode ser tela de carga; imagem não confirmada).
## Próximo teste
1. Uma variável: reduzir memória (`lowmem`/texturas menores ou `--zram` maior) e repetir; se o SIGSEGV em FMOD sumir/mudar
   de lugar, era memória. Se repetir com folga de RAM, investigar FMOD (banco/saída de áudio) e testar `DTR_NOOP` p/ autenticação.
2. Conferir no RG43H (2 GB) para separar "falta RAM" de "bug do FMOD/loader".

## Plano original de teste
1. Copiar `dist/ballxpit-port.zip` descompactado para `/roms/ports/` e o APK para `/roms/ports/ballxpit/`.
2. `scripts/r36s-teste1.sh` para `/tmp` no aparelho; rodar com `LIMIT=1200` (primeira abertura extrai os dados).
3. Ler `/tmp/bxp-teste1/` (launch.log, mem.log, reports/shots). Distingue: setup ok? primeiro quadro? queda RenderGraph? OOM?
4. Confirmação visual, som e controle: usuário.
