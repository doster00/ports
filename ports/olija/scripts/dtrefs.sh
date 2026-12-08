export PATH="$HOME/.dotnet:$PATH" DOTNET_ROOT="$HOME/.dotnet"
cd ~/gk/olija/patch && tr -d '\r' < /mnt/d/Projetos/ports/olija/scripts/dtrefs.cs > dtrefs.cs && dotnet run dtrefs.cs -- Assembly-CSharp.dll "$@"
