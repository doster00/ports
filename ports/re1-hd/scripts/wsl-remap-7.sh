# endereços globais e imports: sRender::mpInstance, tabela de alpha func, thunks d3d9/steam
cd ~/re1-hd-work/RE1-Remake-Recomp
T=/mnt/d/Projetos/ports/re1-hd/tools/remap; W=~/re1-hd-work/remap; PY=~/re1-hd-work/venv/bin/python
echo "== sRender"; python3 $T/srender.py $W/gog.lst
echo "== alpha table (permutação 1..8)"; $PY $T/cmptabs.py $W/gog.lst ~/re1-hd-gog/bhd.exe
echo "== imports"; $PY $T/imports.py ~/re1-hd-gog/bhd.exe $W/gog.lst | grep -E "slot|85ae31|bdc44"
