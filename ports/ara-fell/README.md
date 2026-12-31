# Ara Fell (GOG, Unity 2019.2 Mono)

Rota: portmaster-unity (`android` armv7) com um `ua_host` corrigido. Pacote pronto em [Releases](https://github.com/doster00/ports/releases) (`arafell-*`); o jogo não vai junto.

- **R36S:** cerca de 60 imagens por segundo em jogo, memória estável, 20 minutos sem queda (por capturas; só o começo foi jogado).
- Som e botões na mão ainda sem conferência. 720x720, 1024x768 e 1280x720 só no PC; painel em pé não testado.
- Você fornece a versão de Windows do jogo, em `ports/arafell/gamedata`.

Estado e correções em [STATUS.md](STATUS.md). `src/procfix.py` serve a outros jogos Unity de 32 bits que mostram `Cores = 0, Memory = 0mb` no log.
