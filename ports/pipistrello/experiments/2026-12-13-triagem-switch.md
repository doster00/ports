# 13/12/2026 — triagem inicial da edição Switch

Entrada local em `<pasta-do-jogo>`.

| Arquivo (versão no nome) | Tamanho | Resultado de `swpkg.py nsp --hash` |
|---|---:|---|
| `[v262144].nsp` | 449.354.520 bytes | Cabeçalho `00 00 00 00`; PFS0 rejeitado |
| `[v196608].nsp` em `Russian Machine Translation (25.11.2025)/` | 52.705.632 bytes | Cabeçalho `00 00 00 00`; PFS0 rejeitado |

Ambos estavam abertos por outro processo quando `Get-FileHash` tentou a leitura. SHA-256 e build-id indisponíveis. A listagem do arquivo `Pipistrello and the Cursed Yoyo.7z` em Downloads também falhou no 7-Zip. A causa dos cabeçalhos inválidos não foi determinada. Nenhum ExeFS/RomFS foi obtido desses arquivos.

Referência da build Windows da demo: `D:/Projetos/handheld-utils/contexto/memoria/pipistrello.md`.
