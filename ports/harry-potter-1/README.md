# Harry Potter and the Sorcerer's Stone (Xbox, recompilação ARM64)

Versão de teste ALPHA-1. Você fornece a sua imagem `.iso` da versão de Xbox dos EUA.

Pacote pronto em [Releases](https://github.com/doster00/ports/releases) (`hp1ss-*`); o jogo não vai junto.

Aqui fica só o nosso código: host Linux, renderizador OpenGL ES, instalador e scripts. O código traduzido do executável do jogo **não** está nesta pasta;
os scripts o geram da sua cópia, com o [XboxXBERecomp](https://github.com/TGP482/XboxXBERecomp) (MIT).

- **R36S:** cerca de 52 imagens por segundo em média (25 na fase mais pesada), lógica sempre a 25 passos; 25 fases em 15 minutos sem queda.
- 720x720, 1024x768, 1280x720 e painel em pé: só no PC. Som e botões na mão ainda sem conferência.

Estado em [STATUS.md](STATUS.md).
