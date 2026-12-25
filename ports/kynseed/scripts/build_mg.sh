# usage: scripts/build_mg.sh  (Git Bash) - pristine tree -> patches -> dll
set -e
cd "$(dirname "$0")/.."
git -C build/mg checkout -q MonoGame.Framework
python scripts/patch_monogame.py build/mg/MonoGame.Framework | tail -1
dotnet build -p:KynDefs="$KYNDEFS" src/monogame/MonoGame.Framework.csproj -c Release -o build/out/mg -v q 2>&1 | grep -E " error |Erro\(s\)" | sort -u | head -30
