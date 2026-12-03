#!/bin/bash
# Aggelos e Aggelos 2 (Switch): lista o RomFS e extrai só o ExeFS (base + atualização).
# Chaves do console do doster00 em ~/sw/keys/prod.keys (600), nunca impressas. NSPs: estudo apenas, não distribuir.
set -e
export DOTNET_ROOT="$HOME/.dotnet" DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export PATH="$HOME/.dotnet:/usr/bin:/bin"
X="dotnet $HOME/sw/nx_extract/nx_extract.dll $HOME/sw/keys/prod.keys"
N="/mnt/c/Users/usuario/Downloads/Aggelos [NSP]"
OUT=/mnt/d/Projetos/ports/aggelos/gamedata/switch
hide() { grep -v -i -E '[0-9a-f]{32}' || true; }
run() {  # nome base update
    local name=$1 base=$2 upd=$3 o="$OUT/$1"
    echo "===== $name"
    $X --keys "$base" "$upd" 2>&1 | hide | tail -4
    rm -rf "$o"; mkdir -p "$o"
    $X "$base" "$upd" "$o/list" --list > "$o/romfs-list.txt" 2>&1 || true
    hide < "$o/romfs-list.txt" | head -60
    echo "linhas da lista: $(wc -l < "$o/romfs-list.txt")"
    $X "$base" "$upd" "$o" --code-only 2>&1 | hide | tail -15
    find "$o" -maxdepth 3 -type f -not -name romfs-list.txt | head -30
}
run aggelos  "$N/Aggelos [010004D00A9C0000][v0].nsp"    "$N/Aggelos [010004D00A9C0800][v131072].nsp"
[ "${1:-}" = "2" ] && run aggelos2 "$N/Aggelos 2 [010040F01EC60000][v0].nsp" "$N/Aggelos 2 [010040F01EC60000][v393216].nsp"
exit 0
