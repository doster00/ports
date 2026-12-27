#!/bin/bash
# WSL: gera src/somaps/SoCctors.cs a partir dos assemblies de um APK do port. Uso: run.sh <apk>
set -e
export DOTNET_ROOT=$HOME/.dotnet DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1; S=/mnt/d/Projetos/ports/souldiers
rm -rf ~/gk/so-cctors; cp -r $S/scripts/cctors ~/gk/so-cctors; cd ~/gk/so-cctors
CECIL=$HOME/gk/pmu-fox/tools/asmpatch/out/any/Mono.Cecil.dll $DOTNET_ROOT/dotnet build -c Release -o out -v q 2>&1 | grep -E "error|Elapsed"
rm -rf ~/gk/so-man; mkdir ~/gk/so-man; unzip -qoj $1 'assets/bin/Data/Managed/*.dll' -d ~/gk/so-man
$DOTNET_ROOT/dotnet out/cctors.dll ~/gk/so-man $S/build/jitwarm-ref.txt $S/build/so-cctors.txt | grep -v PURO
{ echo "// gerado por scripts/cctors/run.sh: classes do jogo com construtor estatico puro (so nomes)"; echo "static class SoCctors { public static readonly string[] List = {"; sed 's/.*/"&",/' $S/build/so-cctors.txt; echo "}; }"; } > $S/src/somaps/SoCctors.cs
