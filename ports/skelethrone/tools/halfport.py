# Gera um .port com as texturas (assets/texgroups/*.yytex) reduzidas pela metade pelo yytexhalf.
# Uso: python3 halfport.py <entrada.port> <saida.port> <yytexhalf> <pasta_tmp>
import os
import subprocess
import sys
import zipfile

src, out, tool, tmp = sys.argv[1:5]
os.makedirs(tmp, exist_ok=True)
zi = zipfile.ZipFile(src)
tex = [n for n in zi.namelist() if n.startswith('assets/texgroups/') and n.endswith('.yytex')]
before = after = 0
for i, n in enumerate(tex):
    a = os.path.join(tmp, 'in.yytex')
    b = os.path.join(tmp, os.path.basename(n))
    with open(a, 'wb') as f:
        f.write(zi.read(n))
    subprocess.run([tool, a, b], check=True, stdout=subprocess.DEVNULL)
    before += os.path.getsize(a)
    after += os.path.getsize(b)
    if i % 100 == 0:
        print('texturas', i, '/', len(tex), flush=True)
os.remove(os.path.join(tmp, 'in.yytex'))
print('texturas: %d MB -> %d MB' % (before >> 20, after >> 20), flush=True)
with zipfile.ZipFile(out, 'w', allowZip64=True) as zo:
    for info in zi.infolist():
        n = info.filename
        if n.endswith('/'):
            zo.writestr(info, b'')
            continue
        if n in tex:
            data = open(os.path.join(tmp, os.path.basename(n)), 'rb').read()
            zo.writestr(zipfile.ZipInfo(n, date_time=info.date_time), data, compress_type=zipfile.ZIP_DEFLATED, compresslevel=6)
        else:
            zo.writestr(zipfile.ZipInfo(n, date_time=info.date_time), zi.read(n), compress_type=info.compress_type)
zo = zipfile.ZipFile(out)
last = max(i.header_offset for i in zo.infolist())
print('pronto:', os.path.getsize(out) >> 20, 'MB; último header em', last >> 20, 'MB', 'OK' if last < 2**31 else 'ACIMA DE 2 GiB')
