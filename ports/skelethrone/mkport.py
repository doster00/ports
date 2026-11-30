# Monta skelethrone.port (zip sem compressão) = base.port + assets/ do jogo Windows.
# Uso: python mkport.py <pasta_jogo> <base.port> <saida>
import os
import shutil
import sys
import zipfile

src, base, out = sys.argv[1:4]
SKIP_EXT = ('.exe', '.dll', '.ico', '.lnk')
SKIP = ('goglog.ini', 'goggame-galaxyFileList.ini', 'steam_appid.txt')
tmp = out + '.tmp'
shutil.copyfile(base, tmp)
with zipfile.ZipFile(tmp, 'a', zipfile.ZIP_STORED, allowZip64=True) as z:
    for root, dirs, files in os.walk(src):
        dirs[:] = [d for d in dirs if d != '__redist']
        for f in sorted(files):
            if f.lower().endswith(SKIP_EXT) or f in SKIP or f.startswith(('goggame-', 'unins000')):
                continue
            p = os.path.join(root, f)
            rel = os.path.relpath(p, src).replace(os.sep, '/')
            if rel == 'data.win':
                rel = 'game.droid'
            z.write(p, 'assets/' + rel)
os.replace(tmp, out)
z = zipfile.ZipFile(out)
n = z.namelist()
print(len(n), 'entradas;', os.path.getsize(out) // 2**20, 'MB')
print([x for x in n if 'game.droid' in x or 'libyoyo' in x])
