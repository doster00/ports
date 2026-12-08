#!/bin/bash
# UnMetal (Switch): NSP base v0 + atualização v262144 -> ExeFS/RomFS em gamedata/switch/.
# Chaves: ~/sw/keys/prod.keys (do console do usuário, nunca impressas). Saída = dados do jogo: nunca distribuir.
set -e
export DOTNET_ROOT="$HOME/.dotnet" DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export PATH="$HOME/.dotnet:/usr/bin:/bin"
H=/mnt/d/Projetos/claude/tools/switch
N="${DOWNLOADS:-/mnt/c/Downloads}/Unmetal [NSP]"
B="$N/UnMetal [01008F4014A74000][v0].nsp"
U="$N/UnMetal [01008F4014A74800][v262144].nsp"
P=/mnt/d/Projetos/ports/unmetal
O=$P/gamedata/switch
hide() { grep -v -i -E '[0-9a-f]{32}' || true; }
mkdir -p "$O"
python3 -I $H/swpkg.py nsp "$B" --hash | grep -E "cnmt|Program|Control|Meta|Legal|Data|NCA|ok|FAIL" | hide
python3 -I $H/swpkg.py nsp "$U" --hash | grep -E "cnmt|Program|Control|Meta|Legal|Data|NCA|ok|FAIL" | hide
X="dotnet $HOME/sw/nx_extract/nx_extract.dll $HOME/sw/keys/prod.keys"
$X --keys "$B" "$U" 2>&1 | hide | tail -3
rm -rf "$O/x"; mkdir -p "$O/x"
$X "$B" "$U" "$O/x" 2>&1 | hide | tail -6
rm -rf "$O/ExeFS" "$O/romfs"; mv "$O/x/ExeFS" "$O/ExeFS"; mv "$O/x/RomFS" "$O/romfs"; rm -rf "$O/x"
ls -la "$O/ExeFS"; du -sh "$O/romfs"
