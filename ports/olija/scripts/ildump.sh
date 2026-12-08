export PATH="$HOME/.dotnet:$PATH" DOTNET_ROOT="$HOME/.dotnet"
cd ~/gk/olija/patch && tr -d '\r' < /mnt/d/Projetos/ports/olija/scripts/ildump.cs > ildump.cs && dotnet run ildump.cs -- Assembly-CSharp.patched.dll "$@"
