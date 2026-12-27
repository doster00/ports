#!/bin/bash
D=~/gk/okko/decomp; mkdir -p $D
DOTNET_ROOT=$HOME/.dotnet ~/.dotnet/tools/ilspycmd -t OptionsControls "$HOME/gk/okko/game/Okko The Exiled_Data/Managed/Assembly-CSharp.dll" > $D/OptionsControls.cs 2>&1
grep -n -A25 "void ChangeOptionsSetting_Video_Resolution\|void ChangeOptionsSetting_Video_ScreenMode" $D/OptionsControls.cs | head -80
grep -n "Screen\.\|resolutions" $D/OptionsControls.cs | head -30
