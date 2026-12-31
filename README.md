# Ports (dArkOS / PortMaster)

Ports e correções que fizemos para consoles portáteis Linux ARM (RG52 Mini, RG43H/V, R36S), reunidos de
pastas soltas em 22/11/2026. Cada pasta tem um `README.md` (ou `PORT.md`, quando já havia um README) com
estado, aparelhos e o que o jogador precisa fornecer.

**Nada aqui é arquivo de jogo.** APK, OBB, ISO, dados, bibliotecas do jogo e binários de terceiros
(loaders NextOS, gmloader-next, portmaster-unity, FMOD, Defold, runtimes) ficam de fora; cada README diz de
onde vem o que falta. Código gerado a partir do binário de um jogo (recompilações) também não entra.

| Port | Estado | Aparelhos |
|---|---|---|
| [9 Kings](ports/9kings/) | cai ao abrir (SIGSEGV na libunity) | R36S, RG43H |
| [BioShock (correção do port do PortMaster)](ports/bioshock/) | parcial | RG52 Mini (RG43V previsto) |
| [Blasphemous Delta](ports/blasphemous/) | funciona (cutscenes: parcial) | RG52 Mini |
| [Burnout 3: Takedown (Xbox, recompilação)](ports/burnout3/) | encerrado | RG52 Mini |
| [Children of Morta](ports/children-of-morta/) | parado | RG52 Mini |
| [Cult of the Lamb](ports/cult-of-the-lamb/) | GOG: abre, lento (4–8 fps) | RG52 Mini |
| [Enter the Gungeon](ports/enter-the-gungeon/) | funciona | RG52 Mini |
| [Cuphead Delta / Cuphead Lite](ports/cuphead/) | Delta funciona; Lite não testado | RG52 Mini |
| [Donkey Kong Country Returns (recompilação estática)](ports/dkcr-recomp/) | em andamento | RG52 Mini e R36S (alvo) |
| [Dwarf Journey](ports/dwarf-journey/) | bloqueado | — |
| [FIFA 26 Delta (base FIFA 14 Android)](ports/fifa26-delta/) | funciona, falta teste final | RG52 Mini (RG43 previsto) |
| [God of War Collection (patch RG52)](ports/god-of-war-collection/) | funciona; dispensável na 1.8 | RG52 Mini |
| [Graveyard Keeper](ports/graveyard-keeper/) | pausado | RG52 Mini |
| [Hades](ports/hades/) | funciona | RG52 Mini, RG43H, R36S |
| [Haiku, the Robot](ports/haiku-the-robot/) | funciona | R36S |
| [Infinitevania](ports/infinitevania/) | jogável (30 fps cadenciados) | RG43H |
| [Killer Instinct (correção para o ki-recomp)](ports/killer-instinct/) | funciona | RG52 Mini |
| [Kynseed](ports/kynseed/) | joga (16–60 fps); menu com atualização | R36S |
| [Level Devil](ports/level-devil/) | funciona, falta teste final | RG52 Mini |
| [Monster Hunter Tri (correção RG52)](ports/monster-hunter-3/) | funciona | RG52 Mini |
| [Monster Sanctuary](ports/monster-sanctuary/) | funciona | R36S |
| [Moonlighter](ports/moonlighter/) | não testado | RG43H |
| [N-Gage no EKA2L1](ports/eka2l1-ngage/) | funciona (N-Gage clássico) | RG52 Mini |
| [Need for Speed Underground 2 (tela larga)](ports/nfsu2/) | funciona; relato de carregamento infinito em outro RG52 | RG52 Mini |
| [New Super Mario Bros. Wii (recompilação + VGX)](ports/nsmbw-recomp/) | funciona no RG43H; R36S lento, pausado | RG43H, R36S |
| [Otherworld Legends](ports/otherworld-legends/) | não testado | RG52 Mini |
| [Pokémon Anil (rotação no RG52)](ports/pokemon-anil-rg52/) | não confirmado no RG52 | RG52 Mini |
| [Raider Kid and the Ruby Chest](ports/raider-kid/) | roda (som/controle não conferidos) | RG43H |
| [Red Dead Redemption](ports/red-dead-redemption/) | sem imagem | RG52 Mini |
| [Sea of Stars](ports/sea-of-stars/) | pausado | RG52 Mini |
| [Skelethrone](ports/skelethrone/) | não testado | — |
| [Skul: The Hero Slayer](ports/skul/) | funciona (rota Linux) | RG52 Mini, R36S |
| [The Swords of Ditto](ports/swords-of-ditto/) | parado | RG43V (falta RAM); 2 GB previsto |
| [UnderMine](ports/undermine/) | funciona, falta teste final | RG52 Mini |
| [Vampire Survivors](ports/vampire-survivors/) | funciona | RG52 Mini, R36S |
| [Wario Land: Shake It! (rotação no RG52)](ports/wario-land-rg52rot/) | funciona | RG52 Mini |
| [Well Dweller](ports/well-dweller/) | parcial | RG52 Mini |
| [Winter Burrow](ports/winter-burrow/) | bloqueado | RG52 Mini |
| [Aggelos](ports/aggelos/) | jogável (30 fps, ritmo do jogo) | RG43H (R36S em teste) |
| [Crypt Custodian](ports/crypt-custodian/) | jogável | RG43H, R36S |
| [Animal Well (rota Switch)](ports/animal-well/) | encerrado (já há port no PortMaster) | RG43H ~20 fps, R36S ~9 q/s |
| [DREDGE](ports/dredge/) | pausado (Continue abre o mundo) | RG43H |
| [Resident Evil HD Remaster](ports/re1-hd/) | pausado (shaders convertidos; nada executado) | RG43H (alvo) |
| [Rush Rally Origins](ports/rush-rally-origins/) | jogável (~27 fps); falta pacote | R36S |
| [Need for Speed Carbon (correções num port de terceiros)](ports/nfs-carbon/) | menu ok, abertura 30 fps | RG43H (RG52 Mini sem confirmação) |
| [Nine Sols](ports/nine-sols/) | só analisado, parado | — |
| [Core Keeper](ports/core-keeper/) | só analisado, inviável no R36S | — |
| [GRIME](ports/grime/) | só analisado, parado | — |
| [Absolum](ports/absolum/) | em andamento (primeira fase com HUD correto por captura) | RG43H Pro |
| [BALL x PIT](ports/ball-x-pit/) | abre a 10–16 fps e cai em ~110 s (falta RAM) | R36S |
| [Battle Chasers: Nightwar](ports/battle-chasers/) | parado (APK exige a assinatura Crunchyroll) | R36S |
| [Chained Echoes](ports/chained-echoes/) | parado (falta memória na 1ª cena) | R36S |
| [Gunbrella](ports/gunbrella/) | introdução jogável por captura, ~21 fps; parado | R36S |
| [Infernax](ports/infernax/) | em ajuste de desempenho | RG43H Pro |
| [No Place for Bravery](ports/no-place-for-bravery/) | parado (APK fecha após Play Integrity) | R36S |
| [Olija](ports/olija/) | roda a 30 fps; ritmo do jogo ~0,5x em correção | R36S |
| [Poly Bridge 3](ports/poly-bridge-3/) | só analisado (rotas encerradas) | — |
| [Tails of Iron](ports/tails-of-iron/) | jogável ~19 fps irregular (CPU + calor) | R36S |
| [Torchlight II (DroidPlay)](ports/torchlight2/) | título e menus a 6–8 fps; fase sem memória | R36S (RG43H a testar) |
| [Torchlight II (rota NextOS)](ports/torchlight2-nx/) | menus com texto; fps de menu 3–12 | R36S |
| [UnMetal](ports/unmetal/) | 1ª fase a 56–60 fps; falta conferir START/som/proporção | R36S |
| [Wonder Boy: The Dragon's Trap](ports/wonder-boy/) | chega ao menu; som/controle/saves não conferidos | RG43H |
| [Beat Cop](ports/beat-cop/) | abre até o menu; controle sem efeito, imagem não confirmada | R36S |
| [Bō: Path of the Teal Lotus](ports/bo-teal-lotus/) | Start + Select instalado; retorno ao menu por testar | RG43H |
| [CrossCode](ports/crosscode/) | jogável; falta medir sessão longa | R36S |
| [Diablo II RUS (patch para dArkOS)](ports/diablo2-rus/) | funciona | RG52 Mini |
| [FOX n FORESTS](ports/fox-n-forests/) | roda (13–17 fps nas fases) | R36S |
| [F-Zero GX](ports/fzero-gx/) | em andamento: roda no PC (WSL), sem imagem | RG43H (alvo) |
| [Gestalt: Steam & Cinder](ports/gestalt/) | só analisado | — |
| [Lone Fungus](ports/lone-fungus/) | jogável; correção das caixas de texto em 4:3 por confirmar | R36S |
| [Mega Man 11](ports/mega-man-11/) | só analisado | RG43H (alvo) |
| [Minishoot' Adventures](ports/minishoot-adventures/) | fase a 30 fps no RG43H | RG43H (R36S sem memória suficiente nos testes) |
| [Ninja Gaiden: Ragebound](ports/ninja-gaiden-ragebound/) | primeira fase jogável por captura (~20 q/s) | RG43H |
| [Okko the Exiled](ports/okko/) | jogável a 60 fps; som e controle ok | RG43H |
| [Pipistrello and the Cursed Yoyo](ports/pipistrello/) | abre o jogo (~20 q/s no jardim) | RG43H |
| [Primal Planet](ports/primal-planet/) | fase 1 jogável por captura (~28 fps) | RG43H |
| [Psychonauts](ports/psychonauts/) | roda do título ao acampamento; em otimização | R36S |
| [Slain: Back from Hell](ports/slain/) | jogável (15–24 fps nas fases); efeito CRT por testar | R36S |
| [Souldiers](ports/souldiers/) | jogável; ajuste de tela do RG52 por testar | R36S, RG52 Mini |
| [Torchlight](ports/torchlight/) | jogável; giro no RG52 por confirmar | RG43H, RG52 Mini |
| [Valfaris (correções)](ports/valfaris/) | roda sem travadas; 576x432 a 30 fps em avaliação | R36S |
| [The Witcher 2](ports/witcher-2/) | em andamento: swapchain Vulkan pronta, sem quadros do jogo | RG43H |
| [ZENONIA](ports/zenonia/) | pausado: jogo alcançado, mapa sai preto | R36S |
| [Ara Fell](ports/ara-fell/) | ALPHA: ~60 fps em jogo; falta conferir som e botões; menu com atualização | R36S |
| [Harry Potter 1 (Xbox, recompilação)](ports/harry-potter-1/) | ALPHA: ~52 fps em média; falta conferir som e botões; menu com atualização | R36S |
| [Mighty Gunvolt (Switch)](ports/mighty-gunvolt/) | ALPHA: ~55 fps na fase; falta conferir som e botões; menu com atualização | R36S |

## Ferramentas

- [`ferramentas/apkport`](ferramentas/apkport/): analisa um APK, escolhe a rota e gera o port.
- [`ferramentas/portgen`](ferramentas/portgen/): gerador de ports Unity (loader NextOS) e GameMaker.
- [`ferramentas/forceclose`](ferramentas/forceclose/): START + L3 fecha jogos e ports travados no dArkOS.

A base de conhecimento (rotas, lições, ferramentas de Switch, dArkOS) fica no repositório privado
[doster00/handheld-utils](https://github.com/doster00/handheld-utils).

Ports e ferramentas por doster00.

Estado atualizado em 25/12/2026.

## Licenças

Veja [LICENCAS.md](LICENCAS.md).
