# Refaz skelethrone.port: tira splash.png do base.port (é do Deltarune), põe game.droid primeiro e
# comprime (deflate) as texturas .yytex para o zip ficar abaixo de 2 GiB: o leitor de zip do runner
# não acha entradas depois de 2 GiB.
# Uso: python3 repack.py <entrada.port> <saida.port>
import sys
import zipfile

src, out = sys.argv[1:3]
zi = zipfile.ZipFile(src)
names = [n for n in zi.namelist() if n != 'assets/splash.png']
first = [n for n in names if n == 'assets/game.droid']
rest = [n for n in names if n != 'assets/game.droid']
with zipfile.ZipFile(out, 'w', allowZip64=True) as zo:
    for n in first + rest:
        info = zi.getinfo(n)
        if n.endswith('/'):
            zo.writestr(info, b'')
            continue
        comp = zipfile.ZIP_DEFLATED if n.endswith('.yytex') else zipfile.ZIP_STORED
        zo.writestr(zipfile.ZipInfo(n, date_time=info.date_time), zi.read(n), compress_type=comp, compresslevel=6)
zo = zipfile.ZipFile(out)
last = max(i.header_offset for i in zo.infolist())
print('entradas', len(zo.infolist()), 'último header em', last // 2**20, 'MB', 'OK' if last < 2**31 else 'ACIMA DE 2 GiB')
