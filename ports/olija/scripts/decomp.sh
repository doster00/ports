export PATH="$HOME/.dotnet:$HOME/.dotnet/tools:$PATH" DOTNET_ROOT="$HOME/.dotnet"
which ilspycmd || ls ~/.dotnet/tools
M=~/gk/olija/game/Olija_Data/Managed
O=~/gk/olija/decomp; mkdir -p $O
for t in XboxOneInput SC_LoadingAnimationOlija SC_OlijaSaveStateLoader; do
  ilspycmd -t $t $M/Assembly-CSharp.dll > $O/$t.cs 2>&1; wc -l $O/$t.cs
done
cp $O/*.cs /mnt/d/Projetos/ports/olija/experiments/ 2>/dev/null || { mkdir -p /mnt/d/Projetos/ports/olija/experiments; cp $O/*.cs /mnt/d/Projetos/ports/olija/experiments/; }
