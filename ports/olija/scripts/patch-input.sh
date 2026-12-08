set -e
export PATH="$HOME/.dotnet:$PATH" DOTNET_ROOT="$HOME/.dotnet"
G=~/gk/olija-work/olija; T=~/gk/olija/patch; rm -rf $T; mkdir -p $T
cd $T
python3 - "$G/Olija.apk.before-input" <<'PY'
import zipfile,sys
z=zipfile.ZipFile(sys.argv[1])
n=[x for x in z.namelist() if x.endswith('Managed/Assembly-CSharp.dll')]; print(n)
open('Assembly-CSharp.dll','wb').write(z.read(n[0]))
for x in z.namelist():
  if x.endswith('.dll') and 'Managed/' in x: open(x.split('/')[-1],'wb').write(z.read(x))
PY
tr -d '\r' < /mnt/d/Projetos/ports/olija/patch/olija-input.cs > olija-input.cs
OLIJA_STREAM=${OLIJA_STREAM:-} OLIJA_TEXLOG=${OLIJA_TEXLOG:-} dotnet run olija-input.cs -- Assembly-CSharp.dll Assembly-CSharp.patched.dll 2>&1 | tail -6
cp Assembly-CSharp.patched.dll /mnt/d/Projetos/ports/olija/patch/ 
python3 /mnt/d/Projetos/ports/olija/patch/apkrepl.py $G/Olija.apk $G/Olija.apk.before-input assets/bin/Data/Managed/Assembly-CSharp.dll=$T/Assembly-CSharp.patched.dll
sha256sum $G/Olija.apk
