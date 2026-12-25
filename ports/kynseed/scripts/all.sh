# Git Bash: build + patch + WSL run. usage: all.sh <seconds> <capture name>
cd "$(dirname "$0")/.."; bash scripts/build_mg.sh
for p in shims/KynShim/KynShim shims/WindowsSpecific/WindowsSpecific; do dotnet build src/$p.csproj -c Release -o build/out/$(basename $p) -v q 2>&1 | grep -E " error " | sort -u | head; done
dotnet build src/patcher/patcher.csproj -c Release -o build/out/patcher -v q 2>&1 | grep " error " | sort -u | head
cp build/out/mg/MonoGame.Framework.dll build/out/KynShim/KynShim.dll build/out/WindowsSpecific/WindowsSpecific.dll build/libs/
build/out/patcher/kynpatch.exe build/gog build/libs build/patched | tail -3
MSYS_NO_PATHCONV=1 wsl -d Ubuntu-26.04 -- env $ENVS bash /mnt/d/Projetos/ports/kynseed/scripts/wsl_run.sh $1 /mnt/d/Projetos/ports/kynseed/captures/$2 $3
