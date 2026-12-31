Mighty Gunvolt (Switch, versão 2.1.0) - @NN@, @DATA@
Port: doster00. Runtime NVN -> OpenGL ES: NextOS (GPL-3.0). Jogo: Inti Creates.

ESTE PACOTE NÃO TRAZ O JOGO. Use a sua cópia original do Mighty Gunvolt para Switch (versão 2.1.0, título 01008C001F324000).

Instalação
1. Extraia o ZIP na pasta "ports" do cartão (fica ports/MightyGunvolt.sh e ports/mightygunvolt/).
2. No PC, extraia ExeFS e RomFS da sua cópia.
3. No PC, com Python 3, dentro de ports/mightygunvolt/ferramentas:
     python preparar_dados.py <pasta ExeFS> <pasta RomFS> <cartão>/ports/mightygunvolt/data
   São cerca de 50 MB. O script recusa outra versão do jogo.
4. Abra "Mighty Gunvolt" no menu Ports.

Ajustes seus vão em ports/mightygunvolt/port.env; o defaults.env é trocado a cada atualização.
Tela: 16:9 com faixas (NEXTOSSETTINGS.txt, video.aspect=preserve; "stretch" estica para 4:3).

Controles: botões do Switch na posição física. Select + Start fecha o jogo.
Saves: ports/mightygunvolt/saves.
Na primeira vez cada shader é traduzido e guardado em shader-cache; pode haver engasgos curtos.
Antes do jogo abre um menu: Iniciar jogo, Atualizar port, Enviar log. Uma atualização não toca nos dados do jogo, nos saves nem no port.env.
Para pular o menu: crie ports/mightygunvolt/port.env com a linha "export MGV_NOMENU=1".
Em caso de problema, use "Enviar log" no menu (ou mande ports/mightygunvolt/log.txt).

O que foi testado
- R36S (640x480): menus a cerca de 58 imagens/s, fase a cerca de 55, imagem conferida por capturas.
- Som, botões na mão e gravação depois de vencer uma fase: ainda não conferidos por uma pessoa.
- 720x720, 1024x768, 1280x720 e painel em pé: não testados.
