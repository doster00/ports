#!/bin/bash
ls -la ~/sw/keys ~/sw/nx_extract | head -20
ls ~/sw/droidplay-core/dm/games | head -40
ls ~/sw/ | head -40
export DOTNET_ROOT=~/.dotnet PATH=~/.dotnet:$PATH DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
dotnet ~/sw/nx_extract/nx_extract.dll 2>&1 | head -20
ls ~/sw/nx_extract/*.cs ~/sw/nx_extract/../nx_extract* -d 2>/dev/null
