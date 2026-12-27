#!/bin/bash
# Zenonia (Switch): NSZ base v0 + atualização v131072 -> NSP -> ExeFS/RomFS em gamedata/switch/.
# Chaves: ~/sw/keys/prod.keys (do console do usuário, nunca impressas). Saída = dados do jogo: nunca distribuir.
set -e
export DOTNET_ROOT="$HOME/.dotnet" DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export PATH="$HOME/.dotnet:/usr/bin:/bin"
H=/mnt/d/Projetos/claude/tools/switch
N="PASTA-DO-JOGO"
P=/mnt/d/Projetos/ports/zenonia
O=$P/gamedata/switch
T=$P/gamedata/nsp
hide() { grep -v -i -E '[0-9a-f]{32}' || true; }
mkdir -p "$O" "$T"
B="$T/base-v0.nsp"; U="$T/upd-v131072.nsp"
[ -f "$B" ] || python3 -I $H/nsz2nsp.py "$N/Zenonia [01006BE029808000][v0] (0.23 GB).nsz" "$B"
[ -f "$U" ] || python3 -I $H/nsz2nsp.py "$N/Zenonia [01006BE029808800][v131072] (0.19 GB).nsz" "$U"
python3 -I $H/swpkg.py nsp "$B" --hash | grep -E "cnmt|Program|Control|Meta|Legal|Data|NCA|ok|FAIL|type|version" | hide
python3 -I $H/swpkg.py nsp "$U" --hash | grep -E "cnmt|Program|Control|Meta|Legal|Data|NCA|ok|FAIL|type|version" | hide
X="dotnet $HOME/sw/nx_extract/nx_extract.dll $HOME/sw/keys/prod.keys"
$X --keys "$B" "$U" 2>&1 | hide | tail -3
rm -rf "$O/x"; mkdir -p "$O/x"
$X "$B" "$U" "$O/x" 2>&1 | hide | tail -6
rm -rf "$O/ExeFS" "$O/romfs"; mv "$O/x/ExeFS" "$O/ExeFS"; mv "$O/x/RomFS" "$O/romfs"; rm -rf "$O/x"
ls -la "$O/ExeFS"; du -sh "$O/romfs"; ls "$O/romfs" | head -30
