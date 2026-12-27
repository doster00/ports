# Lone Fungus (Switch 1.0.2) → R36S: estado

- Atualizado: 24/12/2026
- **usuário sobre o test03 (4:3): "bastante jogável", mas o texto saía das caixas. Corrigido no test04, visto só no qemu; instalado no R36S, falta ele confirmar.**
- Instalado e empacotado: binário sha256 `eac876ec25f02436…`; `build/pacote/lonefungus-test04.zip` (+ `-source.zip`), sem dados do jogo. `bin/lonefungus-nx.test03` é o anterior.
- No console: `bin/lonefungus-nx.test02` e `LoneFungus.sh.test02` são a versão anterior; `saves.before-4x3` é cópia dos saves (iguais aos atuais).
  Voltar: copiar os dois `.test02` por cima dos atuais.

## test04: caixas de texto e menus no 4:3 (24/12/2026)
Causa: `lf_view_full` esticava 4/3 toda imagem de 640x360, e a moldura do item (6974), as caixas de diálogo (1052) e das estátuas (3044) e as páginas
do menu (895, 1042, 7200, 7116) são imagens desse tamanho; o texto e os ícones ficavam na posição original.
Correção (`lf_ev.h`, `agg_present.h`): 1052, 3044 e 7151 não esticam; 6974 estica e a âncora dos textos (964) desce junto; com página de menu aberta a
imagem vira 640x360 centrada com faixas (`lf_pagina`).
| Tela | qemu | R36S |
|---|---|---|
| Item encontrado (2 itens, texto de 1 a 3 linhas), Relics, mapa, pausa, configurações, Equip do santuário | ok por imagem | não visto |
| Caixa de diálogo, estátua, assistência | não visto (só pela regra) | não visto |
Teste: `LF_TESTE_ITEM=seg:item` abre a janela de item; `LF_INPUT_SALA` e `LF_FF_SALA` contam desde a entrada na sala; `LF_SAVES=<pasta>` no `qemu-test.sh`.
Imagens e nomes de objetos do jogo: `scripts/ccn/{ib,names,dlg}.py`.

## test03: 4:3 e velocidade (24/12/2026)
**4:3** (`LF_VIEW_H=480`, ligado pelo lançador em painel 4:3; `LF_43=0` no `port.env` volta ao 16:9): a janela do jogo passa de 640x360 para
640x480, sem esticar; mostra mais cenário. ~310 de 450 salas enchem a tela; as mais baixas e o menu ficam com faixas. Objetos de tela cheia de 640x360
(cortina de entrada, vinhetas) são esticados na vertical (`lf_view_full`). Visto por captura no R36S: 2 salas, transição, pausa e mapa.
**Não vistos em 4:3:** morte, salvar, chefes, sala de 432, textos de história dentro da sala.

Mesmo roteiro (`captures/keys-longo.txt`, de 80 a 200 s, uma rodada cada, ~80 °C), lógica a 60/s em todas:
| Versão | desenhos/s média | p10 | CPU média |
|---|---|---|---|
| test02, 16:9 | 37,2 | 29,0 | 1207 MHz |
| test03, 16:9 | **48,4** | 36,4 | 1020 MHz |
| só atalhos das condições, 4:3 | 34,2 | 28,1 | 1048 MHz |
| test03, 4:3 | **37,5** | 33,9 | 1028 MHz |

**60 imagens/s não foi alcançado**: o 16:9 chega a 60 em trechos leves; o teto é o calor (CPU ~1 GHz a 81 °C) e, em 4:3, também a GPU.
O que deu ganho (tudo em `src/agg/lf_ev.h`; `LF_EVFAST=0` desliga, `LF_EVCHK=1` compara com o original; 0 diferenças no qemu em milhões de casos):
1. condições quentes em C (vetor[x,y]==N, valor e texto alterável, camada visível) e expressão constante sem passar pelo avaliador;
2. tabela compacta que rejeita ~40% dos grupos sem ler os dados deles (`LF_EVTAB`);
3. grupo OU verdadeiro varria os ~800 tipos de objeto (6,6% da thread): agora só os tocados;
4. `memset` do SDK entrava por sinal (~2,5% da thread): desvio direto para `xx_native_memset`.

## Validação no R36S (dArkOS, 640x360 na tela 640x480)
| Item | Estado |
|---|---|
| Título, menus, configuração do save, história, mapa, HUD, textos | ok por captura |
| Andar, pular, atacar, trocar de sala, levar dano, morrer e renascer | ok por captura (entrada roteirizada) |
| Velocidade | 57,6 passos/s (normal 60) e 30,7 imagens/s em média em 9 min; 10 de 96 amostras abaixo de 55 passos/s |
| Sessão longa | 580 s sem cair; 403 MB livres, estáveis; 78–84 °C, CPU quase sempre em 1008 MHz |
| Save & Quit, fechar, reabrir e carregar | ok |
| Abrir pelo cgroup do ES, SELECT+START, ES de volta | ok |
| Som | falta de áudio no buffer em 2 de 573 segundos registrados; volume em 0 nos testes, **ninguém ouviu** |
| Controle | A, START, R, direita, baixo e SELECT+START chegam ao jogo pelo evdev; o mapa na mão **não foi conferido** |
| Chefes, áreas avançadas, tela de bloom | **não testados** |
| RG52 (painel em retrato) | orientação não testada |

## O que foi preciso no R36S
1. Textos invisíveis: NanoVG usa culling e a emulação do clip control inverte a face → `glFrontFace` invertido no shim.
2. Quedas por som (`waves=4294967295`, `WAVE_REPLACE_IN_USE`): corridas do SDK → `src/agg/lf_audio.h` e âncoras em `build.py`.
3. Desempenho: pulo de desenho do próprio motor (`lf_ev.h`), sprites em lote (`lf_batch.h`), espera do áudio 1 → 5 ms (`lf_audio.h`) e
   thread de GL fora do núcleo do jogo (`lf_glthread.h`). Medidas por etapa em
   `D:/Projetos/claude/port-knowledge/entries/clickteam-switch-r36s-performance.md`.

## Em aberto
- `LF_AUDIO_TROCA` ainda aparece (3 em 9 min): um som novo perde até ~85 ms do começo. Tratado sem queda; causa não encontrada.
- Para subir mais: eventos ainda são ~63% da thread (perfil `captures/or43.perfsoma`). Candidatos: textos em qualificadores (2/35, `lf_f_text`), colisão 2/3
  (`main+0xb0f90`), "para cada" 2/44 (`main+0xb7120`), ações; em 4:3, custo de GPU por quadro. Se for o desenho: os tiles de água (programa 61) copiam o fundo um a um (6 trocas de FBO por quadro).
- Área com bloom lenta: `LF_BLOOM_STEP=3` (efeito visual não conferido).

## Próximo teste
o usuário pega um item, abre o menu e fala com um personagem no test04 (4:3). Depois: som, botões, morte e um chefe. Se algo falhar, guardar `ports/lonefungus/log.txt` antes de reabrir.

## Descartado
- Limitar a GPU a 400 MHz para esfriar a CPU: pior (33,4 contra 37,5 em 4:3). Páginas grandes: o kernel do R36S não tem.
- Bloom como custo da 1.ª fase (programas 16 e 61 não são o bloom). `AGG_FLUSH_EVERY` 0 ou 16: igual. Prefetch dos eventos: ganho pequeno.
- Thread de GL sem afinidade: o kernel a põe no núcleo do jogo e o ganho some.
