#!/bin/bash
# WSL: regenera o port e empacota sem dados do jogo. Saída: dist/arafell-<versão>.zip
set -e
S=/mnt/d/Projetos/ports/arafell; B=$HOME/gk/ports/arafell-src; OLD=$HOME/gk/pmu-armhf; P=$B/arafell; GAME=$HOME/gk/arafell/game
export PMUNITY_REPO=$HOME/gk/pmu-arafell PMU_TPK=$(find $HOME/gk/venv -path '*UnityPy/resources/lzma.tpk' | head -1)
PMU=$HOME/gk/target-pmu-arafell/release/pmu; mkdir -p $P/hooks $S/dist
[ -f $P/port.toml.orig ] || cp $P/port.toml $P/port.toml.orig
T=$(mktemp); cp "$GAME/Ara Fell_Data/Managed/Assembly-CSharp.dll" $T
for x in 88032:026 88057:026 87984:027; do printf "\\${x#*:}" | dd of=$T bs=1 seek=${x%:*} conv=notrunc 2>/dev/null; done
sed "s/@NEW@/$(sha256sum $T | cut -d' ' -f1)/" $S/src/hooks/post_convert.sh > $P/hooks/post_convert.sh; rm $T
rm -f "$P/Ara Fell.sh"
python3 - $P/port.toml.orig $P/port.toml <<'PY'
import re, sys
s = open(sys.argv[1]).read()
def rep(pat, new):
    global s
    s, n = re.subn(pat, lambda m: new, s, count=1, flags=re.M)
    if not n: raise SystemExit('nao achei: ' + pat)
rep(r'^porter = \[.*\]', 'porter = ["doster00"]')
rep(r'^desc = ""', 'desc = "A story-driven 16-bit style role-playing game set on the floating island of Ara Fell."')
rep(r'^genres = \[.*\]', 'genres = ["rpg", "adventure"]')
rep(r'^availability = ".*"', 'availability = "paid"')
rep(r'^publisher = ""', 'publisher = "Dangen Entertainment"')
rep(r'^hooks = .*', 'hooks = {post_convert = "hooks/post_convert.sh"}')
# resources.assets tem 2,13 GiB e a APK aceita 2 GiB: so os mapas de sombra e luz (Shadow*, Lights*, 705 MB de gradientes) viram ASTC 4x4;
# sprites, tiles e letras ficam em RGBA exato. A regex do Rust nao tem negacao: esta casa com todo nome que nao comeca por essas palavras
def nao_prefixo(ws):
    alt = set()
    pre = {w[:i] for w in ws for i in range(len(w))}
    for q in pre:
        nx = ''.join(sorted({w[len(q)] for w in ws if w.startswith(q)}))
        alt.add(q + '$'); alt.add(q + '[^' + nx + ']')
    return '^(?:' + '|'.join(sorted(alt)) + ')'
X = nao_prefixo(['Shadow', 'Lights'])
for n, w in (('Shadow_8', 0), ('Lights_8', 0), ('Shade', 1), ('Lita', 1), ('Cloud', 1), ('S', 1), ('Font', 1), ('Shadows', 0)): assert bool(re.search(X, n)) == bool(w), n
rep(r'^steps = .*', 'steps = ["shaders", "settings", "audio", "quality", "textures"]')
s += '\n[convert.textures]\nblock = [4, 4]\n' + "exact_names = '" + X + "'\n"
rep(r'^UA_PAD_NAME = .*', 'UA_PAD_NAME = "Xbox Wireless Controller"\nUA_KEYMAP = "select:back"')
rep(r'^\[controls\]', '[controls]\n"D-Pad / left stick" = "Move"\nA = "Confirm, jump, interact"\nB = "Cancel"\nX = "Crawl, more information"\nY = "Menu"\n"L / R" = "Previous / next page"\nSelect = "Map"\nStart = "Settings"')
rep(r'^args = \[\]', 'args = ["--rewired-joysticks", "2"]')
open(sys.argv[2], 'w').write(s)
PY
cd $B; $PMU port new arafell --data $GAME > $S/experiments/port-new.txt 2>&1 || { tail -30 $S/experiments/port-new.txt; exit 1; }
python3 $S/src/launcher-patch.py "$P/Ara Fell.sh"; bash -n "$P/Ara Fell.sh"
A=$OLD/tools/asmpatch/out/linux-arm64/asmpatch; U=${UAHOST:-$OLD/runtime/host/out/ua_host}; ls -la $A $U
$PMU port package arafell --out $B/out --donors $S/donors --runtime $OLD --ua-host $U --asmpatch-bin $A --pmu ${PMU_DIR:-$HOME/gk/pmu-arafell-out} \
  --pmhlslcc-bin $HOME/gk/portmaster-unity/tools/hlslcc/out/linux-arm64/pmhlslcc --media-licenses $OLD/runtime/media/out/licenses --no-build \
  > $S/experiments/port-package.txt 2>&1 || { tail -40 $S/experiments/port-package.txt; exit 1; }
tail -8 $S/experiments/port-package.txt
V=$(sed -n "s/^VERSION = '\(.*\)'/\1/p" $S/src/launcher-patch.py); 
T=$(mktemp -d); (cd $T && unzip -q $B/out/arafell.zip); mkdir -p $T/arafell/shaders; cp $S/src/shaders/*.glsl $T/arafell/shaders/
{ echo "# The port's settings, replaced by every update. Yours go in port.env (same folder): what it sets wins."; cat $T/arafell/port.env; } > $T/arafell/defaults.env; rm $T/arafell/port.env
sed -i 's#are in `ports/arafell/port.env`;#are in `ports/arafell/defaults.env`; to change one, create `ports/arafell/port.env`;#' $T/arafell/README.md
cat $S/src/README-extra.md >> $T/arafell/README.md
python3 /mnt/d/Projetos/claude/tools/device/portmenu/stage.py $T arafell "Ara Fell" $V "#4aa3c7" --logs log.txt log.prev.txt patchlog.txt menu.txt port.env \
  --keep gamedata Game_Data data lib assets AraFell.apk main.1.com.pmunity.arafell.obb android_package.json plugins.map answers.env .setup_done patchlog.txt port.env keepes menu.cfg
! grep -rlIi "brun[o]" $T || { echo "nome pessoal no pacote"; exit 1; }
rm -f $S/dist/arafell-$V.zip; (cd $T && zip -qr $S/dist/arafell-$V.zip .); rm -r $T
python3 - $S/dist/arafell-$V.zip <<'PY'
import sys, zipfile
z = zipfile.ZipFile(sys.argv[1]); n = z.namelist(); print('testzip', z.testzip(), len(n), 'arquivos')
print('dados do jogo (deve ser vazio):', [x for x in n if x.lower().endswith(('.assets', '.ress', '.unity3d', '.resource', 'assembly-csharp.dll', 'globalgamemanagers'))])
PY
sha256sum $S/dist/arafell-$V.zip; ls -la $S/dist
