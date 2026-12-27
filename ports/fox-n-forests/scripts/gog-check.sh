#!/bin/bash
# Extrai (sem executar) o instalador GOG Linux e confere protecao, loja e rota.
P=/mnt/d/Projetos/ports/foxnforests; SH=$HOME/Downloads/fox_n_forests_1_0_77365.sh
G=$HOME/fox/gog; mkdir -p $HOME/fox
sha256sum "$SH"
[ -d "$G" ] || { mkdir "$G"; (cd $HOME/fox && python3 -I - "$SH" "$G" <<'PY'
import sys,zipfile
z=zipfile.ZipFile(sys.argv[1]); print('teste zip:',z.testzip()); z.extractall(sys.argv[2])
PY
); }
D=$(find $G -type d -name '*_Data' | head -1); R=$(dirname "$D"); echo "R=$R"; ls -la "$R"; cat $G/data/noarch/gameinfo
for e in "$R"/*.x86*; do echo "## $e"; sha256sum "$e"; python3 -I $P/scripts/elf-bind-check.py "$e" | grep -E 'entry|ENTRY|\.text|\.bind'; done | tee $P/experiments/elf-bind-check-gog.txt
ls -la "$D/Managed"; find "$D/Plugins" "$D/Mono" -type f
S="/mnt/c/Program Files (x86)/Steam/steamapps/content/app_603400/depot_603404/FOXnFORESTS_Data"
[ -d "$S" ] && diff -rq "$S" "$D"
export DOTNET_ROOT=$HOME/.dotnet
mkdir -p $HOME/fox/dec-gog
for a in Assembly-CSharp PRG_CommonUnity PRG_CommonUnityBase; do $HOME/.dotnet/tools/ilspycmd -p -o $HOME/fox/dec-gog/$a "$D/Managed/$a.dll" >/dev/null 2>$HOME/fox/$a.err & done; wait
cd $HOME/fox/dec-gog
grep -rnE "Steamworks|RestartIfNecessary|IsSubscribed|Galaxy|GOG|[Ll]icen[sc]e|Entitle|AuthSession" --include=*.cs . | grep -v '^./[^:]*/InControl' | head -50
