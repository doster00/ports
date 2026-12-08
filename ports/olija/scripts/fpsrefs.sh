export PATH="$HOME/.dotnet:$PATH" DOTNET_ROOT="$HOME/.dotnet"
cd ~/gk/olija/patch && tr -d '\r' < /mnt/d/Projetos/ports/olija/scripts/fpsrefs.cs > fpsrefs.cs && dotnet run fpsrefs.cs -- ${1:-Assembly-CSharp.dll}
