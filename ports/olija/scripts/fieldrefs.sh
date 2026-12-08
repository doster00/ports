export PATH="$HOME/.dotnet:$PATH" DOTNET_ROOT="$HOME/.dotnet"
cd ~/gk/olija/patch && tr -d '\r' < /mnt/d/Projetos/ports/olija/scripts/fieldrefs.cs > fieldrefs.cs && dotnet run fieldrefs.cs -- Assembly-CSharp.dll "$@"
