# Enter the Gungeon

| | |
|---|---|
| Estado | **funciona** (lutas e andares seguintes não medidos) |
| Aparelhos | RG52 Mini |
| Como funciona | pmunity, rota android: build GOG Linux 2.1.9 (Unity 2017.4.27f1, Mono ARMv7) no player Android da Unity, rodando no `ua_host`; texturas ASTC 4x4; som pelo player Wwise do ua_host |
| O jogador fornece | instalador GOG Linux 2.1.9 do jogo base (em `enterthegungeon/gamedata`) |
| Terceiros (não inclusos) | portmaster-unity (pmunity, `ua_host`, `asmpatch`), doador Unity 2017.4.27f1 Mono ARMv7 |
| Licença do que está aqui | nossos scripts |

- `port.toml`: receita do `pmunity port new` (asmpatch `auto` + `playmaker-loadlock` + `unity-object-null`, camadas do
  ua_host em `[runtime]`). `package.sh` gera o pacote (variáveis `PMUNITY`, `PYTHON`, `DONORS`).
- `Enter the Gungeon.sh`, `enterthegungeon.ini`, `exitwatch.py`: launcher, gptokeyb2 só com o atalho de saída e o
  vigia de Select+Start (no RG43H/RG52 o gptokeyb2 não vê a combinação).
- `rg52-desempenho/`: medições e ajustes do RG52 Mini (22/11/2026). Ver `LEIA-ME.md` lá.

No RG52 (Breach parada): 14 fps como instalado (opções do jogo no Alto) → ~44 fps com as opções no Baixo em
1280x720; 36–42 fps na masmorra. O modo 960x540 "Pixel Perfect" dava 52–60 fps, mas cortava a imagem no painel e foi
desligado. Controles no RG52: perfil "Microsoft X-Box 360 pad" do InControl, sem d-pad virando analógico (o RG52 tem
dois analógicos, apesar de o PortMaster declarar `ANALOG_STICKS=0`) e o Select só como Back.

Nenhum arquivo do jogo está nesta pasta.
