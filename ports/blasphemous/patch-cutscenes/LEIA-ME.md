# Patch de cutscenes do Blasphemous Delta

Testado no RG52 Mini (RK3562) com dArkOS. O adaptador usa o FFmpeg do
sistema com decodificação H.264 pelo Rockchip e leitura de quadros em uma
thread separada. A reprodução por software é usada se o decodificador
Rockchip encerrar antes de produzir quadros. O áudio das cenas continua
a cargo do FMOD do jogo.

## Aplicar

1. Feche o jogo. Na pasta `ports/blasphemous-delta/` do cartão, faça
   uma cópia de `libsmq-adapter.so` para poder restaurá-lo.
2. Extraia o ZIP e copie a pasta `ports` para a raiz do cartão de ROMs.
   Confirme a substituição de `libsmq-adapter.so`. O arquivo vazio
   `cutscenes` deve ficar ao lado dele.
3. Abra Blasphemous Delta pelo menu Ports. O port precisa estar instalado
   e ter o APK da sua cópia Android. O setup existente extrai os vídeos
   do APK quando necessário. O firmware precisa ter o comando `ffmpeg`.

Use com a versão do Blasphemous Delta cujo adaptador original tem este
SHA-256.

    d5d7b9d566d48866d97055fb45630196bca14f8f7e935bab77554ebde47bc7b8

SHA-256 do adaptador deste patch.

    60646eca9f7a9c63a5c4ed4fde75b01439bab30155747dad3ee5d58e2b21f6b6

## Desfazer

Com o jogo fechado, restaure a cópia de `libsmq-adapter.so` e remova o
arquivo `cutscenes` se ele foi adicionado pelo patch.

## Teste e código-fonte

A abertura foi conferida no RG52 Mini com imagem, narração e efeitos,
seguida de gameplay e saída normal para o menu. O pulo manual e as
cutscenes posteriores ainda não foram testados.

O código-fonte correspondente está em `fonte/smq-adapter.c`, distribuído
sob GPL-3.0-or-later. O adaptador usa as funções exportadas pelo loader
NextOS e inclui trechos adaptados do port Cuphead Delta.

Compile em Linux ARM64 com GCC.

    gcc -O2 -fPIC -shared -nostdlib fonte/smq-adapter.c -o libsmq-adapter.so

