# Estado do projeto

- Atualizado em: 01/12/2026 — **PARADO a pedido do doster00** (provavelmente inviável no R36S).
- Jogo: GRIME 1.3.5 (71223), instalador GOG Windows em `C:/Users/usuario/Downloads/GRIME_1.3.5_(71223)_win_gog`.
- Engine: Unity 2021.3.30f1 Mono (cabeçalho do `data.unity3d`), Windows x86-64, D3D11.
- Dados: ~6,4 GB, quase tudo em `StreamingAssets/aa` (Addressables, 1549 arquivos, um bundle de 2,07 GB).
- Plugins nativos: Galaxy64/GalaxyCSharpGlue (GOG), steam_api64, Rewired_DirectInput/WindowsGamingInput, sqlite3,
  Substance.Engine + substance_sse2_blend (precisaria de versão ARM ou stub).
- Rota em tese: pmunity `android` (doador Mono armv7 2021.3.30f1, que não existe; editor não instalado).
- Motivo da parada: R36S ~895 MB; Infinitevania (Unity 2022.3, 2D, 2,7 GB de dados) já usa ~900 MB no RG43H.
  Setup pediria 13–19 GB livres no cartão. Nenhum `pmu port check` rodado; nada medido em aparelho.
- Retomar só com alvo RG43H (2 GB): instalar o editor 2021.3.30f1 + Android, gerar o doador, extrair com innoextract,
  rodar `pmu port check`, medir RSS.
- Validação: nenhuma.
