#!/usr/bin/env python3
"""Prepara o Cuphead Delta a partir do APK do usuario (chamado pelo launch.sh na primeira execucao).

O usuario coloca o APK (qualquer nome .apk) dentro desta pasta. Este script:
  - confere se o APK e mesmo o Cuphead Delta (arm64, Unity/IL2CPP, bancos do FMOD)
  - extrai lib/arm64-v8a/*.so -> lib/ e assets/ -> assets/
  - grava em .setup-ok qual APK foi usado; um APK novo na pasta refaz a preparacao

Uso:
    python3 setup.py            # prepara (relatorio em setup.log)
    python3 setup.py --check    # sai 0 se ja esta preparado
    python3 setup.py --apk      # mostra o nome do APK preparado (o launch.sh passa ao adaptador)
"""
import glob, json, os, shutil, sys, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
MARK = os.path.join(HERE, '.setup-ok')
TESTED_UNITY = b'2017.4.40f1'
REQUIRED = [
    'lib/arm64-v8a/libmain.so', 'lib/arm64-v8a/libunity.so', 'lib/arm64-v8a/libil2cpp.so',
    'assets/bin/Data/Managed/Metadata/global-metadata.dat', 'assets/AssetBundles/atlas_bakery',
]


def stamp(path):
    st = os.stat(path)
    return {'bytes': st.st_size, 'mtime': int(st.st_mtime)}


def apks():
    return sorted({os.path.basename(p) for p in glob.glob(os.path.join(HERE, '*.[aA][pP][kK]'))})


def load_mark():
    try:
        return json.load(open(MARK))
    except (OSError, ValueError):
        return {}


def check():
    mark = load_mark()
    name = mark.get('apk')
    if not name or not os.path.isfile(os.path.join(HERE, name)) or mark.get('stamp') != stamp(os.path.join(HERE, name)):
        return False
    ignored = mark.get('ignored', {})
    if any(n != name and ignored.get(n) != stamp(os.path.join(HERE, n)) for n in apks()):
        return False  # APK novo na pasta
    return all(os.path.isfile(os.path.join(HERE, p)) for p in
               ('lib/libunity.so', 'lib/libil2cpp.so', 'assets/bin/Data/Managed/Metadata/global-metadata.dat', 'assets/AssetBundles/atlas_bakery'))


if '--check' in sys.argv:
    sys.exit(0 if check() else 1)
if '--apk' in sys.argv:
    print(load_mark().get('apk', ''))
    sys.exit(0)

LOG = open(os.path.join(HERE, 'setup.log'), 'w')


def out(*a):
    s = ' '.join(str(x) for x in a)
    print('  ' + s, flush=True)
    LOG.write(s + '\n')
    LOG.flush()


def die(msg):
    out('ERRO:', msg)
    sys.exit(1)


# ---- APK: o mais recente da pasta que for o Cuphead Delta
cands = sorted(apks(), key=lambda n: os.path.getmtime(os.path.join(HERE, n)), reverse=True)
if not cands:
    die('nenhum APK encontrado. Copie o APK do Cuphead Delta para a pasta\n'
        '  roms/ports/CupheadDelta/ e abra o jogo de novo.')

apk = None
ignored = {}
for name in cands:
    path = os.path.join(HERE, name)
    try:
        z = zipfile.ZipFile(path)
    except (OSError, zipfile.BadZipFile):
        out('ignorado (nao e um APK valido):', name)
        ignored[name] = stamp(path)
        continue
    missing = [p for p in REQUIRED if p not in set(z.namelist())]
    if missing:
        out('ignorado (nao e o Cuphead (DLC 1.0.2) para arm64):', name)
        LOG.write('  faltando: %s\n' % ', '.join(missing))
        ignored[name] = stamp(path)
        z.close()
        continue
    apk = name
    break
if not apk:
    die('nenhum APK desta pasta e o Cuphead Delta (versao Android com arm64-v8a).')
apk_path = os.path.join(HERE, apk)
out('APK:', apk, '(%.0f MB)' % (os.path.getsize(apk_path) / 1e6))
for name in cands[cands.index(apk) + 1:]:
    ignored[name] = stamp(os.path.join(HERE, name))


def save_mark():
    json.dump({'apk': apk, 'stamp': stamp(apk_path), 'ignored': ignored}, open(MARK, 'w'))


# o APK escolhido ja estava preparado e so apareceram APKs ignorados: nada a extrair
mark = load_mark()
if mark.get('apk') == apk and mark.get('stamp') == stamp(apk_path) and \
        os.path.isfile(os.path.join(HERE, 'lib', 'libunity.so')):
    save_mark()
    out('jogo ja preparado; APKs extras ignorados.')
    sys.exit(0)

unity = z.read('lib/arm64-v8a/libunity.so')
if TESTED_UNITY not in unity:
    out('aviso: versao da Unity diferente da testada (%s); pode nao funcionar.' % TESTED_UNITY.decode())
del unity

members = [i for i in z.infolist() if not i.is_dir() and (
    (i.filename.startswith('lib/arm64-v8a/') and i.filename.endswith('.so')) or i.filename.startswith('assets/'))]
total = sum(i.file_size for i in members)
free = shutil.disk_usage(HERE).free
if free < total + 32 * 1024 * 1024:
    die('espaco insuficiente no cartao: precisa de %.0f MB livres, tem %.0f MB.' % (total / 1e6 + 32, free / 1e6))

# ---- extrai para pastas temporarias e troca no fim (nada fica pela metade se faltar energia)
tmp_lib, tmp_assets = os.path.join(HERE, 'lib.new'), os.path.join(HERE, 'assets.new')
for d in (tmp_lib, tmp_assets):
    shutil.rmtree(d, ignore_errors=True)
    os.makedirs(d)
out('extraindo %.0f MB (pode levar alguns minutos)...' % (total / 1e6))
done = last = 0
for i in members:
    if i.filename.startswith('lib/'):
        dest = os.path.join(tmp_lib, os.path.basename(i.filename))
    else:
        rel = os.path.normpath(i.filename[len('assets/'):])
        if rel.startswith('..') or os.path.isabs(rel):
            continue
        dest = os.path.join(tmp_assets, rel)
        os.makedirs(os.path.dirname(dest), exist_ok=True)
    with z.open(i) as s, open(dest, 'wb') as d:
        shutil.copyfileobj(s, d, 1024 * 1024)
    done += i.file_size
    pct = int(done * 100 / max(total, 1))
    if pct >= last + 10:
        last = pct - pct % 10
        out('  %3d%%' % last)
z.close()

for name, tmp in (('lib', tmp_lib), ('assets', tmp_assets)):
    final = os.path.join(HERE, name)
    shutil.rmtree(final, ignore_errors=True)
    os.rename(tmp, final)

for name in ignored:
    out('aviso: outro APK na pasta foi ignorado:', name)
for d in ('reports', 'home', 'userdata'):
    os.makedirs(os.path.join(HERE, d), exist_ok=True)
save_mark()
out('pronto! (deixe o APK nesta pasta: o jogo le dados dele) abrindo o jogo...')
