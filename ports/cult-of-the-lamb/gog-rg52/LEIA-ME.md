# Cult of the Lamb (GOG) no RG52 Mini: correções de 22/11/2026

Port do pmunity com a build GOG (Unity 2022.3.62f2 Mono, player Android ARMv7), instalado no RG52 como
`cultofthelamb-gog`. A receita e os patches originais (`device-fix/Program.cs`, ua_host com inversão por cena) ficaram
na pasta de trabalho do WSL e não estão aqui. Estes arquivos são as correções aplicadas por cima.

Estado: **abre, mas lento**. Cena de abertura (Game Biome Intro) a 4–8 fps; o processo usa 1,5–1,6 GB dos 1,97 GB
de RAM, com ~200 MB em swap. Medido com `UA_PROF`: UnityMain carregando esqueletos Spine, asset bundles e
instanciando objetos; testes de nulo da Unity em ~20 % das amostras (o `unity-object-null` do asmpatch não se aplica
à Unity 2022).

| arquivo | o que faz | testado |
|---|---|---|
| `cotl-dispatch-sleep.cs` | `DOGames.Threading.DispatchThread` esperava a fila com `Thread.Yield()` e ocupava 86 % de um núcleo o tempo todo; troca por `Thread.Sleep(1)` | aplicado; o jogo segue lento |
| `cotl-orientation-invert.cs` | o hook de orientação do port invertia a imagem só em Splash e Main Menu; o jogo também sai de cabeça para baixo. Inverte em todas as cenas menos `QuoteScreen` | aplicado, **não confirmado** |
| `apkrepl.py` | troca entradas do APK no aparelho (mantém compressão; STORE alinhado em 4; guarda o APK anterior) | sim |
| `cultofthelamb-gog.ini` | gptokeyb2 com Select+Start escrito por extenso | o atalho fecha o jogo junto com o `exitwatch.py` do Enter the Gungeon, chamado pelo launcher |
| `port.env` | o do aparelho: 16:9, `UA_RENDER_SIZE=960x540`, inversão por arquivo, `UA_FUTEX_SPIN=50`, `UA_GL_PROGCACHE=1` | sim |

Os `.cs` rodam com `dotnet run <arquivo>.cs -- IN_DIR OUT_DIR MANAGED_DO_JOGO` (Mono.Cecil). Exigem as DLLs extraídas
do APK instalado; nenhuma DLL do jogo está aqui.

Próximos passos: perfil depois que a cena de abertura termina de carregar (mais de 3 min nela) e comparar com as
outras duas versões no console ("Cult of the Lamb" e "Cult of the Lamb (PC)").
