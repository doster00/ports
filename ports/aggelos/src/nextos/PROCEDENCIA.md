# Procedência destas fontes (GPL3)

- `native/`: árvore `20XX_ArkOS/work/native` do adaptador 20XX da NextOS (runtime PortCompat/Terminator 2D, commit `c0f07d94`,
  já com os remendos de texto do `20XX_ArkOS/tools/build.py`), tirada de `C:\Users\usuario\Downloads\20XX.zip` em 02/12/2026.
  Removidos os cabeçalhos gerados do 20XX (`image_table.h`, `megaman_lc2_contract.h`, `xx_entries.h`): os do Aggelos vêm de `src/tools/prepare.py`.
- `framework/`: nxcompat/nxinput/nxaudio do mesmo pacote (`FRAMEWORK-PIN.json`).
- Licença: GPL3 (`LICENSE`). O binário do port do Aggelos é GPL3; publicar as fontes junto com qualquer distribuição.
- Não editar estes arquivos à mão: as mudanças do Aggelos entram como substituições de texto verificadas em `src/tools/build.py`
  (mesmo método da NextOS), para que a origem continue comparável.
