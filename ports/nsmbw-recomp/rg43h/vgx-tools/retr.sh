#!/bin/bash
set -e
cd $HOME/nsmbw/base-vgx
export DOTNET_ROOT=~/.dotnet DOTNET_CLI_TELEMETRY_OPTOUT=1
L=native-build/logs; mkdir -p $L
[ -d ~/nsmbw/generated-vgx-antes-retraducao ] || cp -a generated ~/nsmbw/generated-vgx-antes-retraducao
T=(nice -n 15 ~/.dotnet/dotnet translator/src/Translator.Cli/bin/Release/net8.0/Translator.Cli.dll); P=projects/nsmbw/recomp.yml
date; echo traduzindo
"${T[@]}" translate-recursive 0x80004050 --project $P --outdir generated/functions \
    --output-metadata generated/base_translation_output.json \
    --production-source-bundle generated/base_translation_sources.bin \
    --no-function-files --prune-stale --threads 6 > $L/translate.log 2>&1 || { tail -25 $L/translate.log; exit 1; }
grep -E "Recursively translated|skipped|warning" $L/translate.log | tail -5 || true
date; echo shards
bash /mnt/d/Projetos/ports/nsmbw-recomp/rg43h/vgx-tools/shv.sh
date; echo compilando
cd ~/nsmbw/build-a64-vgx && nice -n 10 ninja -j8 WiiCompiled > ~/nsmbw/vgx-rebuild.log 2>&1 || { grep -m5 -B2 -A8 "error" ~/nsmbw/vgx-rebuild.log; exit 1; }
tail -2 ~/nsmbw/vgx-rebuild.log
date; echo FIM
