#!/bin/bash
# .NET 10 SDK em ~/.dotnet (só usuário) + build do nx_extract do DroidPlay Core.
set -e
if ! ~/.dotnet/dotnet --list-sdks 2>/dev/null | grep -q "^10."; then
  curl -sSL https://dot.net/v1/dotnet-install.sh -o ~/sw/dotnet-install.sh
  bash ~/sw/dotnet-install.sh --channel 10.0 --install-dir ~/.dotnet > ~/sw/dotnet-install.log 2>&1
fi
export DOTNET_ROOT=~/.dotnet PATH=~/.dotnet:$PATH DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
dotnet --version
cd ~/sw/droidplay-core/dm/tools/nx_extract
dotnet build -c Release -o ~/sw/nx_extract 2>&1 | tail -3
ls ~/sw/nx_extract | grep -i -E 'nx_extract|libhac'
