set -e
cd ~/re1-hd-work/RE1-Remake-Recomp
O=/mnt/d/Projetos/ports/re1-hd/experiments/remap
~/re1-hd-work/venv/bin/python /mnt/d/Projetos/ports/re1-hd/tools/remap/final.py ~/re1-hd-work/remap/sites.json ~/re1-hd-work/remap/assign.json ~/re1-hd-work/remap/gog.calls ~/re1-hd-gog/bhd.exe $O
wc -l $O/patches-gog.txt; grep -c "FALTANDO" $O/patches-gog.txt || true
