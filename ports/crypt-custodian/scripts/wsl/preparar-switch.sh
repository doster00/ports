#!/bin/bash
# Crypt Custodian (Switch): NSZ (base v0 + atualização v196608) -> NSP temporário -> ExeFS/RomFS em gamedata/switch/.
# Chaves: ~/sw/keys/prod.keys (do console do doster00, nunca impressas). Saída = dados do jogo: nunca distribuir.
set -e
export DOTNET_ROOT="$HOME/.dotnet" DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export PATH="$HOME/.dotnet:/usr/bin:/bin"
H=/mnt/d/Projetos/claude/tools/switch
N="/mnt/c/Users/usuario/Downloads/Crypt Custodian [NSZ]"
T=$HOME/ports-work/cryptcustodian/nsp
P=/mnt/d/Projetos/ports/crypt-custodian
O=$P/gamedata/switch
hide() { grep -v -i -E '[0-9a-f]{32}' || true; }
mkdir -p "$T" "$O"
[ -f "$T/base.nsp" ] || python3 -I $H/nsz2nsp.py "$N/Crypt Custodian [0100A4601ECA8000][v0] (0.54 GB).nsz" "$T/base.nsp"
[ -f "$T/upd.nsp" ]  || python3 -I $H/nsz2nsp.py "$N/Crypt Custodian [0100A4601ECA8800][v196608] (0.19 GB).nsz" "$T/upd.nsp"
python3 -I $H/swpkg.py nsp "$T/base.nsp" --hash | grep -E "cnmt|Program|Control|Meta|Legal"
python3 -I $H/swpkg.py nsp "$T/upd.nsp" --hash | grep -E "cnmt|Program|Control|Meta|Legal"
X="dotnet $HOME/sw/nx_extract/nx_extract.dll $HOME/sw/keys/prod.keys"
$X --keys "$T/base.nsp" "$T/upd.nsp" 2>&1 | hide | tail -3
rm -rf "$O/x"; mkdir -p "$O/x"
$X "$T/base.nsp" "$T/upd.nsp" "$O/x" 2>&1 | hide | tail -6
rm -rf "$O/ExeFS" "$O/romfs"; mv "$O/x/ExeFS" "$O/ExeFS"; mv "$O/x/RomFS" "$O/romfs"; rm -rf "$O/x"
ls -la "$O/ExeFS"; du -sh "$O/romfs"
