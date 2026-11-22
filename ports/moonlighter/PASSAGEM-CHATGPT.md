# Moonlighter → portátil Linux ARM (pmunity): primeiros passos

Você vai continuar um port feito com o portmaster-unity ("pmunity"). O mesmo fluxo já funcionou com
o Graveyard Keeper nesta máquina: `D:\Projetos\ports\graveyard-keeper\ESTADO.md` mostra o resultado e
os detalhes. Leia esse arquivo antes de começar.

Máquina: Windows 11 + WSL Ubuntu (usuário `<usuario>`). Fale em português do Brasil.

## Regras

- **Nunca distribua arquivos do jogo** (DLLs, `*_Data`, assets). O zip do port leva só ferramentas e
  doadores; o jogador fornece o jogo.
- Não baixe o jogo nem APKs de terceiros. Use só os arquivos listados abaixo.
- Não invente resultado. Se um passo falhar, registre o erro exato e pare nele.
- Não apague nem altere nada em `D:\Projetos\ports\graveyard-keeper\` nem em `~/gk/ports/graveyardkeeper`
  (port em andamento). Pode ler e reutilizar ferramentas.

## O que já se sabe (19/11/2026)

- Instaladores GOG Linux (mojosetup .sh, que são zip com prefixo) em
  `C:\Users\<usuario>\Downloads\Moonlighter - Complete Edition\`:
  - `moonlighter_between_dimensions_1_14_38_48229.sh`: jogo completo + DLC (1,24 GB de dados). **Use este.**
  - `moonlighter_1_14_38_48229.sh`: só o jogo base, não precisa.
- Unity **2019.2.20f1**, **Mono** (MonoBleedingEdge, .NET 4.x). Pasta do jogo dentro do zip:
  `data/noarch/game/` (`Moonlighter.x86_64` + `Moonlighter_Data/`).
- Plugins nativos: só `libsteam_api.so`, `libCSteamworks.so`, `Plugins/x86_64/ScreenSelector.so` (devem
  virar stubs; confirme com o port check).
- O pmunity lista a série 2019.2, mas só testada até a tela de título no emulador.
- Rota esperada: `android` (player Mono armv7 + `ua_host`), como no Graveyard Keeper.

## Ferramentas já instaladas (reutilize, não reinstale)

- WSL: clone do pmunity em `~/gk/portmaster-unity` (commit 5865747), venv Python em `~/gk/venv`, .NET 8 em
  `~/.dotnet` (asmpatch), Docker (rode com `sudo su - <usuario> -c '...'`; `sg` não existe), Rust 1.88,
  `g++-aarch64-linux-gnu`, ilspycmd em `~/.dotnet/tools`.
- Não use o clone `D:\Projetos\ports\graveyard-keeper\portmaster-unity`: ele tem CRLF e quebra os scripts.
- Windows: Unity Hub 4 com licença Personal do Bruno; editor 2020.3.17f1 instalado.

## Armadilhas já conhecidas

1. **Extraia com Python `zipfile`**, não com `unzip`: no GK o unzip pulou as subpastas. O Python abre o .sh
   direto como zip.
2. **Comandos para o WSL vão por arquivo `.sh`**: `wsl -e bash -lc "..."` em linha perde os `$`. Escreva o
   script num arquivo e rode `wsl -e bash /mnt/d/.../script.sh`.
3. O `port check` compila o asmpatch sozinho se faltar (`tools/asmpatch/build.sh` com `~/.dotnet/dotnet`).
4. Doador: o `debug.keystore` em `C:\Users\<usuario>\.android` não abre no JDK 8. Use `ANDROID_SDK_HOME` e
   `ANDROID_PREFS_ROOT` numa pasta própria e **não mexa** no keystore do Bruno.

## Passos

### 1. Extrair o jogo
Destino: `D:\Projetos\ports\moonlighter\gog\Moonlighter\`. Extraia só `data/noarch/game/*`, sem o prefixo.
Confira: `Moonlighter_Data/Managed/Assembly-CSharp.dll` (3.841.536 bytes) e `globalgamemanagers` existem.
Anote o sha256 do Assembly-CSharp.dll.

### 2. Port check
Num `.sh` dentro do WSL:
```sh
source ~/gk/venv/bin/activate
cd ~/gk/portmaster-unity/convert
python -m pmunity version "/mnt/d/Projetos/ports/moonlighter/gog/Moonlighter/Moonlighter_Data"
python -m pmunity port check "/mnt/d/Projetos/ports/moonlighter/gog/Moonlighter" | tee ~/gk/moonlighter-check.txt
```
Copie a saída para `D:\Projetos\ports\moonlighter\port-check.txt`. Anote: suporte à versão, rota
recomendada, doador pedido (nome exato), shaders, entrada (Rewired?), plugins e como tratar cada um,
tamanho das texturas e se o passo `textures` (ASTC) é necessário.

### 3. Doador 2019.2.20f1 Mono armv7
Só faça este passo se o port check pedir o doador `donor-2019.2.20f1-mono-armv7.apk`.
- **Peça ao Bruno** para instalar no Unity Hub o editor **2019.2.20f1** com **Android Build Support** (com
  OpenJDK e Android SDK & NDK). A instalação passa pela conta dele, então não tente fazer isso por ele.
- Receita do GK (2020.3): `D:\Projetos\ports\graveyard-keeper\donors\receita\LEIA.md`, `DonorBuild.cs`,
  `manifest.json`. O projeto base é `tools/donor/` do pmunity. Os ajustes de API 19 + Gradle foram
  necessários no 2020.3. No 2019.2 tente primeiro o `DonorBuild.cs` original e só aplique esses
  ajustes se o build falhar. Tire do `manifest.json` os pacotes que não compilam.
- Saída: `D:\Projetos\ports\moonlighter\donors\donor-2019.2.20f1-mono-armv7.apk` + sha256 + `build.log`.
  Registre em `donors\receita\LEIA.md` tudo o que precisou mudar.

### 4. Gerar o port (só se 2 e 3 deram certo)
```sh
mkdir -p ~/gk/ports && cd ~/gk/ports
python -m pmunity port new moonlighter --data "/mnt/d/Projetos/ports/moonlighter/gog/Moonlighter"
```
(rodando o pmunity a partir de `~/gk/portmaster-unity/convert`, com o venv ativo; veja como foi feito
em `~/gk/ports/graveyardkeeper/port.toml`.) Em `port.toml`: `porter = ["doster00"]`, store GOG, textures
ASTC conforme o port check. Gere o pacote como no GK (o `pmu` compilado fica em `~/gk/target-pmu`; o
`ua_host` sai do Docker). **Não copie nada para os consoles**: isso fica para o Bruno.

## Entrega

Escreva `D:\Projetos\ports\moonlighter\ESTADO.md` no formato do ESTADO.md do GK:
- o que foi feito e com quais comandos;
- caminhos de tudo o que foi gerado;
- a saída relevante do port check;
- o que falhou, com o erro exato;
- próximo passo.

Escreva "não testado no aparelho" para tudo que não rodou num console.
