#!/usr/bin/env python3
"""Prepara o Swords of Ditto a partir do APK e do OBB do usuario (chamado pelo launch.sh na primeira execucao).

O usuario coloca na pasta do port:
  - o APK do jogo (com lib/arm64-v8a/libyoyo.so, o runner do GameMaker)
  - o OBB do jogo (main.<n>.com.devolver.Swordsofditto.obb, com assets/game.droid e os dados)
Este script junta as duas pecas no ditto.port (zip SEM compressao): o GMLoader-Next le o runner e os dados desse arquivo.

Uso:
    python3 setup.py            # prepara (relatorio em setup.log)
    python3 setup.py --check    # sai 0 se ja esta preparado
"""
import glob, json, os, shutil, sys, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
MARK = os.path.join(HERE, '.setup-ok')
OUT = os.path.join(HERE, 'ditto.port')
RUNNER = 'lib/arm64-v8a/libyoyo.so'
DATA = 'assets/game.droid'


def stamp(path):
    st = os.stat(path)
    return {'bytes': st.st_size, 'mtime': int(st.st_mtime)}


def find(ext):
    return sorted(glob.glob(os.path.join(HERE, '*.' + ext)) + glob.glob(os.path.join(HERE, '*.' + ext.upper())))


def check():
    try:
        mark = json.load(open(MARK))
    except (OSError, ValueError):
        return False
    apks, obbs = find('apk'), find('obb')
    if not os.path.isfile(OUT) or len(apks) != 1 or len(obbs) != 1:
        return False
    return mark.get('apk') == stamp(apks[0]) and mark.get('obb') == stamp(obbs[0]) and mark.get('out', {}).get('bytes') == os.path.getsize(OUT)


if '--check' in sys.argv:
    sys.exit(0 if check() else 1)

LOG = open(os.path.join(HERE, 'setup.log'), 'w')


def out(*a):
    s = ' '.join(str(x) for x in a)
    print('  ' + s, flush=True)
    LOG.write(s + '\n')
    LOG.flush()


def die(msg):
    out('ERRO:', msg)
    sys.exit(1)


apks, obbs = find('apk'), find('obb')
if len(apks) != 1:
    die('coloque exatamente UM arquivo .apk do jogo em %s (achei %d).' % (HERE, len(apks)))
if len(obbs) != 1:
    die('coloque exatamente UM arquivo .obb do jogo em %s (achei %d). Ele fica no celular em Android/obb/<pacote>/ .' % (HERE, len(obbs)))
apk_path, obb_path = apks[0], obbs[0]
try:
    za = zipfile.ZipFile(apk_path)
    zo = zipfile.ZipFile(obb_path)
except zipfile.BadZipFile:
    die('o APK ou o OBB nao e um arquivo zip valido (copia incompleta?).')
if RUNNER not in za.namelist():
    die('o APK nao tem %s (so 32 bits, ou nao e um jogo GameMaker).' % RUNNER)
if DATA not in zo.namelist():
    die('o OBB nao tem %s (arquivo errado ou incompleto).' % DATA)
need = sum(i.file_size for i in zo.infolist() if i.filename.startswith('assets/')) + za.getinfo(RUNNER).file_size
free = shutil.disk_usage(HERE).free
if free < need + 64 * 1024 * 1024:
    die('espaco insuficiente no cartao: precisa de %.0f MB livres, tem %.0f MB.' % (need / 1e6 + 64, free / 1e6))
out('APK:', os.path.basename(apk_path), '(%.0f MB)' % (os.path.getsize(apk_path) / 1e6))
out('OBB:', os.path.basename(obb_path), '(%.0f MB)' % (os.path.getsize(obb_path) / 1e6))
out('montando ditto.port (%.0f MB, sem compressao; pode levar alguns minutos)...' % (need / 1e6))

done = last = 0
tmp = OUT + '.new'
with zipfile.ZipFile(tmp, 'w', zipfile.ZIP_STORED, allowZip64=True) as dst:
    # runner (APK) e imagens de abertura (APK/assets)
    for i in za.infolist():
        if i.filename == RUNNER or (i.filename.startswith('assets/') and not i.is_dir()):
            with za.open(i) as s, dst.open(zipfile.ZipInfo(i.filename), 'w', force_zip64=True) as d:
                shutil.copyfileobj(s, d, 1024 * 1024)
    # dados do jogo (OBB/assets)
    members = [i for i in zo.infolist() if i.filename.startswith('assets/') and not i.is_dir()]
    total = sum(i.file_size for i in members)
    for i in members:
        with zo.open(i) as s, dst.open(zipfile.ZipInfo(i.filename), 'w', force_zip64=True) as d:
            shutil.copyfileobj(s, d, 1024 * 1024)
        done += i.file_size
        pct = int(done * 100 / max(total, 1))
        if pct >= last + 10:
            last = pct - pct % 10
            out('  %3d%%' % last)
za.close()
zo.close()
os.replace(tmp, OUT)
for d in ('reports', 'home', 'save'):
    os.makedirs(os.path.join(HERE, d), exist_ok=True)
json.dump({'apk': stamp(apk_path), 'obb': stamp(obb_path), 'out': {'bytes': os.path.getsize(OUT)}}, open(MARK, 'w'))
out('pronto! (deixe o APK e o OBB nesta pasta) abrindo o jogo...')
