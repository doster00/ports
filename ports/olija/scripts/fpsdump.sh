export PATH="$HOME/.dotnet:$PATH" DOTNET_ROOT="$HOME/.dotnet"
cd ~/gk/olija/patch && tr -d '\r' < /mnt/d/Projetos/ports/olija/scripts/ildump.cs > ildump.cs
for tm in "SCS_LimitFramerate Update" "MLoader Awake 30" "MLoader Update 40"; do echo "== $tm"; dotnet run ildump.cs -- Assembly-CSharp.dll $tm; done
