# Harry Potter and the Sorcerer's Stone (Xbox) — estado

- Atualizado em: 31/12/2026
- Objetivo: jogável no R36S (RK3326, 1 GB), com som, controles, velocidade certa, tela larga e pacote sem arquivos do disco.
- **Rota:** versão de Xbox (USA) recompilada com `TGP482/XboxXBERecomp` (MIT) + host Linux e renderizador GLES próprios (base `hp2-gc`, melhorias do `fable`).
- Disco do usuário: `.7z` em Downloads (ISO CRC32 `40357A58`). `default.xbe` SHA-1 `82ecf164bfb1919d44e116d078c96f484972eb1b`, título 45410037 "Harry Potter: SS",
  XDK 5659, D3D8 comum (sem LTCG). 95 arquivos, 1,9 GB: 75 `.hog`, 18 filmes `.xmv`.
- Trabalho no WSL: `~/hp1` (assets, `config/`, `generated/`, `build-pc`). Ferramentas: `~/hp2/xb`.

## Estado por tipo de prova
| Prova | Estado |
|---|---|
| Tradução | ok: 6.811 funções |
| Imagem no PC | ok: filmes, menu, abertura, Olivaras; 10 fases conferidas por captura (`captures/fases.png`) |
| Imagem no R36S (captura) | ok: 25 fases em sequência, ~13 min (`captures/r36s-fases.png`); ninguém olhou o painel ainda |
| Desempenho no R36S (PGO + ThinLTO) | 25 fases em 900 s sem queda: média de ~52 imagens/s por fase (42–59; estufas do Diffindo 29), lógica 22–25/s, 76–83 °C, memória 361 → 488 MB e parada no fim. Sem PGO era ~48 |
| Gravar e carregar | PC: grava, fecha, "Continue" volta à fase. R36S: grava ("Save successful", arquivos no cartão); carregar só no PC |
| Pacote ALPHA-1 pelo lançador (R36S) | menu, arquivos já copiados reconhecidos, A e Start do controle, saída com Select+Start, ES de volta: ok. Envio de log: ok (código 9REKKS). Primeira abertura pela `.iso`: cópia idêntica no PC (`build/iso.sh`), no console não |
| Telas | 640x480, 720x720, 1024x768, 1280x720 e em pé 720x1280: ok no PC (`captures/tela-*.png`); aparelho só 640x480 |
| Som, demais botões, painel visto por alguém, jogar uma fase até o fim | não testados |

## Como o jogo anda
- **A lógica tem passo fixo de 25 por segundo**, separada da imagem (contador em `0x148CA0`; `logica=` no log). Imagem lenta não deixa o jogo lento.
  O pulo de quadros ([0x36D95C]) existe, mas não é necessário; `HP_RATE=30` só limita as imagens (menos calor).
- Fases: `src/host/fase.cpp` (`HP_LEVEL=nome`, `HP_LEVELS="todas:28"`), lista em `build/fases.txt`. Só para teste.
- Durante uma cena o jogo recusa a troca de fase. Forçar o estado na memória derruba o jogo (`0x17CF61`): era o gancho de teste, não o port.

## Renderizador (`src/host`, do Fable)
- `gles.cpp`, `relay.cpp`, `gles_shader.cpp`: threads jogo → grava → render → troca. `fixo.cpp` transforma o pipeline fixo do D3D8 em programa.
- `skin.cpp`: ossos em SIMD. A malha com ossos sai da fusão de desenhos (`app::Skinned`): `D3DVertexBuffer_Lock2` não marcava o buffer como mudado e
  a fusão usava cópia velha (cabelo e corpo sumiam).
- `tribox.cpp`: busca de colisão nativa (`HP_COLIS` 0/1/2; 2 compara). 0 diferenças em 45.000 buscas no PC.
- `tela.cpp`: tela larga (`HP_WIDE=0` volta a 4:3 com faixas). Câmera em `0x16A4F0`, 2D em `0x1655F0` (base do lote = buffer `[35CDF4]` + `[35CE00]`; `[35CDF0]`
  está um vértice atrasado). Filme = quadro de até 2 desenhos com quadrado de tela cheia: fica em 4:3.
- `CopyRects` não foi feito e nunca apareceu no log.

## MEDIDO no R36S, vídeo nulo, 1296 MHz (31/12/2026) — a rota serve
Janela de 26 a 88 s (a parte mais pesada da rodada), botões automáticos `HP_PAD=auto`, uma rodada de 90 s por linha. Cena não identificada (sem imagem).

| Configuração | passos/s (média / mínimo) | CPU por passo (processo) |
|---|---|---|
| código traduzido puro (`HP_SKIN=0`) | 46 / 28 | 21,8 ms |
| + skinning em SIMD | 53 / 38 | 18,3 ms |
| + cópia nativa para o buffer de vértices | 54 / 40 | 18,1 ms (sem ganho mensurável) |
| idem, sem desenhar malhas (`HP_NOMESH=1`) | **59,5** / 46 | **12,1 ms** |

- As duas primeiras linhas rodaram com o amostrador ligado; as outras duas, não.
- Depois dos ~95 s a rodada fica a 60 passos/s com 40–60% de um núcleo; há um trecho a ~97%.
- **Conta para os gráficos:** ~12 ms por passo que não se pula + ~6 ms por imagem desenhada, na thread do jogo. A 60 passos e 30 imagens por segundo: ~90% de um núcleo.
  (Conta feita antes do PGO/ThinLTO.) Falta somar o custo do renderizador (threads próprias).
- Mais pesada que o Harry Potter 2 (~3 ms por passo).
- `HP_TIMES=1` (cronômetros por bloco) distorce: dobra o tempo por passo por causa das milhares de chamadas. Serve só para ver a estrutura, não para comparar versões.

### Onde vai o tempo (perfil por amostragem, `scripts/perfil.sh`)
- `0x18FAA0`: skinning na CPU, 38% da thread do jogo no original. Laços trocados por `src/host/skin.cpp`, aplicados por `scripts/nativo.py`.
  O skinning foi comparado com o original no PC (`HP_SKIN=2`): 65 milhões de vértices, maior diferença 0,008 (posição) e 2,4e-7 (normal). A cópia não teve essa comparação.
- `0x173FC0` (teste triângulo contra caixa, chamado por `0x176C40`): ~13%. Afeta a jogabilidade; candidato a versão nativa com conferência.
- `0x16FB00`: desenho de uma malha; o jogo tem uma chave própria que o desliga, `[0x36D95C]`. É o ponto para pular desenho em quadro atrasado.
- `0x141770`: quadro.

## Medido no PC (vídeo nulo, 31/12/2026)
- Depois da carga: 60 passos/s, 50–290 desenhos por passo, 36–142 mil vértices por passo, 12–47% de um núcleo do PC (processo inteiro).
- Não se sabe ainda quais cenas são (sem imagem); os ~9 s iniciais e a carga usam um núcleo inteiro.
- Para comparar: o Harry Potter 2 tinha 1.100–1.900 desenhos por quadro antes de agrupar.

## Notas do executável
- Funções chamadas só por ponteiro: `sementes.py` e `orfaos.py -a` (96 de uma vez) + `0x50C60`, `0xFFA70` vistas rodando.
- `0x192710` = SetCopyRectsState (mistura no CopyRects; quem chama: 0xE854B, 0x13990E). O runtime não a substitui: tratar na fase gráfica.
- `0x190D80` ZBias, `0x192010` GetTransform: rodam traduzidas.
- `D3DDevice_SetVertexShaderConstant*` e `SetIndices` não foram achadas e nenhuma chamada a elas apareceu em `d3dfaltando.py`; conferir na fase gráfica.

## Como refazer (WSL)
`scripts/1-extrair.sh <7z>` → `2-gerar.sh` → `sementes.py`, `orfaos.py -a` → `scripts/ciclo.sh` (gera, compila, roda, soma o que faltou). ARM64: `3-compilar.sh a64`.
Teste: `scripts/pc.sh <s> HP_PAD=auto`; no console, `device/nulo.sh <s> HP_PAD=auto` (não para o ES e recusa se houver jogo aberto).

## Gravação (corrigida em 31/12/2026)
A partida do XAPI (`0x154ECB`) sai cedo e não liga `T:`/`U:`; o jogo mostrava "Unable to save". `hooks.cpp` chama a função do próprio jogo que liga as duas pastas (`0x154B80`).
Testes: `build/save.sh` (abre a tela com `HP_SAVEUI`), `build/carrega.sh`. `HP_LOG=1` mostra arquivos e avisos do runtime.

## Pacote
`dist/hp1ss-ALPHA-1.zip` (build 101), instalado no R36S. Gerado por `scripts/pacote.sh ALPHA-N [push]`; antes: `3-compilar.sh a64` → `3b-compilar-lto.sh` → `build/roda.sh`.
`hp1ss` aceito pelo receptor de logs. **Não publicado**: o binário leva o código traduzido do jogo; decisão do doster00. Sem o feed `updates/hp1ss.json`, "Atualizar" responde 404.
Teste pelo lançador: `device/lanc.sh` no console.

## Próximos passos
1. doster00: som, botões, imagem no painel, jogar a primeira fase e gravar no livro.
2. Primeira abertura pela `.iso` no console (no PC a cópia saiu idêntica).
3. Se esquentar muito: `HP_RATE=30` no `port.env` (a velocidade do jogo não muda).

No R36S: dados em `/roms/ports/hp1ss/gamedata/assets`, testes em `/home/ark/hp1x` (`build/dev.sh <s> VAR=...` pelo Git Bash; volume 0).
