# Triagem inicial — Infernax (Nintendo Switch → R36S)

- Data: 2026-12-04
- Objetivo: determinar a rota viável no R36S sem alterar nem distribuir os dados do jogo.
- Fonte local encontrada:
  - `<Downloads>\Infernax [NSZ]\Infernax [010039A016792000][v0] (0.19 GB).nsz`
  - `<Downloads>\Infernax [NSZ]\Infernax [010039A016792800][v327680] (0.18 GB).nsz`
- IDs e versões foram lidos dos nomes dos arquivos; manifesto e hashes internos não foram validados.
- Busca de pastas em Downloads: somente `Infernax [NSZ]` foi localizado; não há pastas extraídas identificáveis como ExeFS/RomFS.
- Inventário WSL (`Ubuntu 26.04.1`, 04/12): `hactool`, `hactoolnet`, `nxdumptool` e `nsz` não encontrados no PATH nem nos arquivos do HOME até profundidade 5. Python 3.14.4 e `cryptography` presentes; `7z` presente.
- A base compartilhada contém `tools/switch/nsz2nsp.py` e `swpkg.py`. O primeiro converte NSZ para NSP sem decifrar; o segundo inspeciona metadados de NSP ou ExeFS já extraído. Nenhum deles fornece ExeFS/RomFS.
- Nenhum pacote foi convertido, decifrado ou editado. Nenhum dado foi copiado para o projeto.
- Engine, build-id, serviços do Horizon e API gráfica ainda não identificados.
- Rota candidata: carregar os NSOs AArch64 originais num runtime Linux ARM, selecionado após a triagem; emuladores Switch não são a rota para o R36S.
- Bloqueio: `swpkg.py exefs` requer ExeFS já extraído. Não decifrar os NSZ nesta etapa.
- Próximo passo: usuário disponibilizar a extração da própria cópia, com atualização aplicada, em `gamedata\exefs\` e `gamedata\romfs\`. Depois, registrar a saída de `swpkg.py exefs` e conferir build-id, imports e backend.
- Hardware alvo: R36S, RK3326, Mali-G31, aproximadamente 1 GB; desempenho e compatibilidade gráfica ainda sem evidência.
- Resultado: apenas triagem dos arquivos locais; sem build ou teste no console.
