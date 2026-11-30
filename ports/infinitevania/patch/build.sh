#!/bin/bash
# Compila o ivpatch (patch/ivpatch) para o aparelho: linux-arm64 autocontido, arquivo único (o dArkOS não tem .NET).
# port.toml [build] commands = ["patch/build.sh"]; sai em $BUILD/ivpatch (ou patch/ivpatch/out/ivpatch).
# Também gera out/any/ivpatch.dll para testar no PC: dotnet out/any/ivpatch.dll MANAGED OUT
set -euo pipefail
cd "$(dirname "$0")/ivpatch"
DOTNET=${DOTNET:-$(command -v dotnet || echo "$HOME/.dotnet/dotnet")}
export DOTNET_ROOT=${DOTNET_ROOT:-$(dirname "$DOTNET")} DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
OUT=${BUILD:-$PWD/out}
"$DOTNET" build ivpatch.csproj -c Release -o out/any -v q -nologo | grep -E "error|warn" || true
[ -f out/any/ivpatch.dll ] || { echo "ivpatch: build failed"; exit 1; }
rm -rf obj/Release/net8.0/linux-arm64
"$DOTNET" publish ivpatch.csproj -c Release -r linux-arm64 --self-contained -p:PublishSingleFile=true \
  -p:PublishTrimmed=true -p:InvariantGlobalization=true -p:DebugType=none -p:TrimmerRemoveSymbols=true \
  -o out/linux-arm64 -v q -nologo | grep -E "error|warn" || true
[ -f out/linux-arm64/ivpatch ] || { echo "ivpatch: linux-arm64 publish failed"; exit 1; }
if LC_ALL=C grep -a -q -F "$PWD" out/linux-arm64/ivpatch; then
  echo "ivpatch: out/linux-arm64/ivpatch names $PWD (delete obj/ and build again)"; exit 1
fi
mkdir -p "$OUT"
cp out/linux-arm64/ivpatch "$OUT/ivpatch"
echo "built $OUT/ivpatch"
