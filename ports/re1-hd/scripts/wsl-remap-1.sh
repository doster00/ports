set -e
W=~/re1-hd-work/remap; mkdir -p $W
cd ~/re1-hd-work/RE1-Remake-Recomp
~/re1-hd-work/venv/bin/python /mnt/d/Projetos/ports/re1-hd/tools/remap/gogcalls.py ~/re1-hd-gog/bhd.exe $W/gog ~/re1-hd-work/gog/gen
grep -c " vt " $W/gog.calls
