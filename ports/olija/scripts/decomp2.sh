export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$PATH" DOTNET_ROOT="$HOME/.dotnet"
M=~/gk/olija/game/Olija_Data/Managed
O=~/gk/olija/decomp/all; mkdir -p $O
[ -f $O/done ] || { ilspycmd -p -o $O $M/Assembly-CSharp.dll >/dev/null 2>&1; touch $O/done; }
cd $O
grep -rln ": BSInput\b" . | head
grep -rn "XboxOneInput\|AddComponent<.*Input>\|RuntimePlatform.Android" --include=*.cs . | grep -v "^./XboxOneInput.cs" | head -40
