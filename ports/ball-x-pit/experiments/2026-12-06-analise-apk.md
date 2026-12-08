# Análise do APK (sem console)

- Data e objetivo observável: 06/12/2026. Decidir se o APK em Downloads serve para a rota Unity IL2CPP (portgen).
- Console físico, firmware, backend e commit/hash executado: nenhum. apkport v2 (`D:/Projetos/ports-github/ferramentas/apkport`, ramo `apkport-v2`) e portgen (`D:/Projetos/ports/portgen`) no Windows.
- Como reproduzir:
  - `cd D:/Projetos/ports-github/ferramentas/apkport && python -m apkport analyze <apk> --json` e `plan <apk> --device rk3326 --json`
  - `cd D:/Projetos/ports/portgen && python portgen.py inspect <apk> --json` → saída 2
  - `unzip <apk> 'lib/arm64-v8a/*'` e então `grep -a -o '.\{0,60\}pairip.\{0,60\}' libunity.so libil2cpp.so`
  - `readelf -d` (WSL) nas libs para ver os NEEDED
- Resultado:
  - apkport: `ready`, rota `unity`, com avisos de repack, CHECK_LICENSE, pairip e asset delivery.
  - portgen: bloqueado por `libpairipcore.so`.
  - `libunity.so` e `libil2cpp.so`: `Pairip removed by geokar's tool. Hi, Google ;)` → binários nativos modificados para remover a proteção.
  - metadata v31 íntegro; NEEDED só de bibliotecas Android comuns.
- Conclusão: rota encerrada com este arquivo pela regra de proteção do hub. Nada gerado.
- Limites: não há cópia original para comparar hashes; não se verificou o que a integração PairIP nativa faz no original.
- Entrada compartilhada: `port-knowledge/entries/protecao-e-licenca.md` (sinal novo: string de remoção nas libs nativas).
