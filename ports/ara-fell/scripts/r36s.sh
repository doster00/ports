#!/bin/bash
# PC (Git Bash): envia test.sh/inject.py, roda e traz log + capturas. uso: r36s.sh <segundos> <tag> "<capturas>" "<injecao>" "<VAR=val>"
H=ark@${R36S_HOST:-$CONSOLE_IP}; S=/d/Projetos/ports/arafell; O=$S/captures/$2; mkdir -p "$O"
cd $S/scripts/device && tar cf - test.sh inject.py | ssh $H 'mkdir -p af-test && tar xf - -C af-test'
ssh $H "bash af-test/test.sh '$1' '$2' '$3' '$4' '$5'"
ssh $H "cd af-test/$2 && tar czf - . && cd .. && rm -rf $2" | tar xzf - -C "$O"
cp "$O/log.txt" "$S/experiments/r36s-$2.log"
python - "$O" <<'P'
import sys, glob, os
from PIL import Image
o = sys.argv[1].replace('/d/', 'D:/', 1); fs = sorted(glob.glob(o + '/shot-*.ppm'), key=lambda f: int(f.rsplit('-', 1)[1][:-4])); ims = [Image.open(f).convert('RGB') for f in fs]
if ims:
    w, h = 480, 480 * ims[0].height // ims[0].width; c = 3; W = Image.new('RGB', (w * c, h * ((len(ims) + c - 1) // c)))
    for k, i in enumerate(ims): W.paste(i.resize((w, h)), (w * (k % c), h * (k // c)))
    W.save(o + '/sheet.png'); [i.save(f[:-4] + '.png') for i, f in zip(ims, fs)]; [os.remove(f) for f in fs]
print(len(ims), 'capturas')
P
