set -e
work=~/gk/olija-work
L=$work/Olija.sh
cp ~/gk/ports/olija/Olija.sh "$L"
sed -i '/^LD_LIBRARY_PATH=.*\.\/ua_host "\$GAMEDIR"$/s#$# </dev/null#' "$L"
grep -q exitwatch "$L" || sed -i '/^\$GPTOKEYB2 "ua_host"/a # Select + Start: exitwatch.py reads the pad itself (python3)\ncommand -v python3 >/dev/null \&\& [ -f "$GAMEDIR/exitwatch.py" ] \&\& python3 "$GAMEDIR/exitwatch.py" "$GAMEDIR" \&' "$L"
bash -n "$L"; grep -n 'exitwatch\|ua_host "\$GAMEDIR"' "$L"
tr -d '\r' < /mnt/d/Projetos/ports/olija/scripts/exitwatch.py > $work/olija/exitwatch.py
rm -rf $work/olija/gamedata/.setup/player $work/olija/setup/pmu.bak 2>/dev/null || true
du -sh $work/olija; ls -a $work/olija $work/olija/gamedata
