#!/bin/bash
export DOTNET_ROOT="$HOME/.dotnet" DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
export PATH="$HOME/.dotnet:/usr/bin:/bin"
dotnet $HOME/sw/nx_extract/nx_extract.dll --help 2>&1 | head -60
ls $HOME/sw/nx_extract | head; ls $HOME/sw/nx_extract/*.cs $HOME/sw/nx_extract/src 2>/dev/null | head
