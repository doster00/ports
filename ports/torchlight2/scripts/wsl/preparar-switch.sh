#!/bin/bash
# Torchlight II (Switch): NSP base v0 + atualização v327680 -> ExeFS/RomFS em gamedata/switch/.
# Chaves: ~/sw/keys/prod.keys (do console do usuário, nunca impressas). Saída = dados do jogo: nunca distribuir.
# Cópia adaptada de crypt-custodian/scripts/wsl/preparar-switch.sh.
set -e
export DOTNET_ROOT="$HOME/.dotnet" DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export PATH="$HOME/.dotnet:/usr/bin:/bin"
H=/mnt/d/Projetos/claude/tools/switch
N="${DOWNLOADS:-/mnt/c/Downloads}/Torchlight 2 [NSP]"
B="$N/Torchlight II [010090400D366000][v0].nsp"
U="$N/Torchlight II [010090400D366800][v327680].nsp"
P=/mnt/d/Projetos/ports/torchlight2
O=$P/gamedata/switch
hide() { grep -v -i -E '[0-9a-f]{32}' || true; }
mkdir -p "$O"
python3 -I $H/swpkg.py nsp "$B" --hash | grep -E "cnmt|Program|Control|Meta|Legal|SHA|ok|FALHA" || true
python3 -I $H/swpkg.py nsp "$U" --hash | grep -E "cnmt|Program|Control|Meta|Legal|SHA|ok|FALHA" || true
X="dotnet $HOME/sw/nx_extract/nx_extract.dll $HOME/sw/keys/prod.keys"
$X --keys "$B" "$U" 2>&1 | hide | tail -3
rm -rf "$O/x"; mkdir -p "$O/x"
$X "$B" "$U" "$O/x" 2>&1 | hide | tail -6
rm -rf "$O/ExeFS" "$O/romfs"; mv "$O/x/ExeFS" "$O/ExeFS"; mv "$O/x/RomFS" "$O/romfs"; rm -rf "$O/x"
ls -la "$O/ExeFS"; du -sh "$O/romfs"
