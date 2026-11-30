#!/bin/bash
set -e
cd $HOME/nsmbw/base-vgx
export DOTNET_ROOT=~/.dotnet DOTNET_CLI_TELEMETRY_OPTOUT=1
T=(nice -n 19 ~/.dotnet/dotnet translator/src/Translator.Cli/bin/Release/net8.0/Translator.Cli.dll); P=projects/nsmbw/recomp.yml; L=native-build/logs; mkdir -p $L
"${T[@]}" emit-base-manifest --project $P --out build/base --functions-dir generated/functions --translation-output-metadata generated/base_translation_output.json --region E > $L/manifest.log 2>&1 || { tail -20 $L/manifest.log; exit 1; }
"${T[@]}" generate-data-init --project $P > $L/data-init.log 2>&1 || { tail -20 $L/data-init.log; exit 1; }
"${T[@]}" emit-build-shards --project $P --base-metadata generated/base_translation_output.json --base-functions-dir generated/functions --native-source-dir runtime/src --out generated/build_shards > $L/shards.log 2>&1 || { tail -30 $L/shards.log; exit 1; }
tail -5 $L/shards.log
grep -l "func_801C1DB0" generated/build_shards/base_common/*.cpp | head -2
grep -c "801c4ea0\|801C4EA0" generated/build_shards/base_registration/* 2>/dev/null | grep -v ":0" | head
