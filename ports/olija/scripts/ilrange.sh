# ilrange.sh TIPO METODO DE ATE : instruções entre os offsets (decimais) DE e ATE do Assembly-CSharp original
export PATH="$HOME/.dotnet:$PATH" DOTNET_ROOT="$HOME/.dotnet"
cd ~/gk/olija/patch && tr -d '\r' < /mnt/d/Projetos/ports/olija/scripts/ildump.cs > ildump.cs && dotnet run ildump.cs -- Assembly-CSharp.dll $1 $2 100000 | grep -v '^var' | awk -v a=$3 -v b=$4 '{o=strtonum("0x" substr($1,4,4)); if(o>=a&&o<=b)print}'
