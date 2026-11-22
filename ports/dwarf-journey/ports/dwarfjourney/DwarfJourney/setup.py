#!/usr/bin/env python3
"""Prepara o Dwarf Journey a partir dos APKs do usuario (chamado pelo launch.sh na primeira execucao).

O usuario coloca os APKs do proprio aparelho Android (qualquer nome .apk) dentro desta pasta.
O jogo vem como bundle: base.apk (assets) + split_config.arm64_v8a.apk (bibliotecas); os outros
splits podem ficar na pasta, sao ignorados. Um APK unico completo tambem serve. Este script:
  - descobre pelo CONTEUDO qual APK tem os assets e qual tem as bibliotecas arm64 do Unity
  - confere que sao do Dwarf Journey (pacote com.OrubeGameStudio.DwarfJourney)
  - extrai lib/arm64-v8a/*.so -> lib/ e assets/ -> assets/ (sem a protecao PairIP, que nao e usada)
  - grava em .setup-ok quais APKs foram usados; um APK novo na pasta refaz a preparacao

Uso:
    python3 setup.py            # prepara (relatorio em setup.log)
    python3 setup.py --check    # sai 0 se ja esta preparado
    python3 setup.py --apk      # mostra o nome do APK com os assets (o launch.sh passa ao adaptador)
"""
import glob, json, os, shutil, sys, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
MARK = os.path.join(HERE, '.setup-ok')
PACKAGE = 'com.OrubeGameStudio.DwarfJourney'
TESTED_UNITY = b'2022.3.62f3'
LIB_REQUIRED = [
    'lib/arm64-v8a/libmain.so', 'lib/arm64-v8a/libunity.so', 'lib/arm64-v8a/libil2cpp.so',
    'lib/arm64-v8a/libfmod.so', 'lib/arm64-v8a/libfmodstudio.so',
]
ASSET_REQUIRED = [
    'assets/bin/Data/data.unity3d', 'assets/bin/Data/Managed/Metadata/global-metadata.dat',
    'assets/Master.bank', 'assets/Master.strings.bank', 'assets/General.bank',
]
SKIP_LIBS = ('pairip', 'gpdeku')  # protecao do Google Play: nao faz parte do jogo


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


def used_ok(mark):
    used = mark.get('used') or {}
    return bool(used) and all(
        os.path.isfile(os.path.join(HERE, n)) and stamp(os.path.join(HERE, n)) == s for n, s in used.items())


def check():
    mark = load_mark()
    if not used_ok(mark):
        return False
    ignored = mark.get('ignored', {})
    for n in apks():
        if n in mark['used']:
            continue
        if ignored.get(n) != stamp(os.path.join(HERE, n)):
            return False  # APK novo na pasta
    return all(os.path.isfile(os.path.join(HERE, p)) for p in
               ('lib/libunity.so', 'lib/libil2cpp.so', 'assets/bin/Data/data.unity3d', 'assets/General.bank'))


if '--check' in sys.argv:
    sys.exit(0 if check() else 1)
if '--apk' in sys.argv:
    print(load_mark().get('assets_apk', ''))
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


def is_game(z):
    """O manifesto binario guarda o nome do pacote em UTF-16 (ou UTF-8)."""
    try:
        m = z.read('AndroidManifest.xml')
    except KeyError:
        return False
    key = PACKAGE.encode('utf-16-le')
    return key in m or PACKAGE.encode() in m


cands = sorted(apks(), key=lambda n: os.path.getmtime(os.path.join(HERE, n)), reverse=True)
if not cands:
    die('nenhum APK encontrado. Copie os APKs do Dwarf Journey (base.apk e\n'
        '  split_config.arm64_v8a.apk) para a pasta roms/ports/DwarfJourney/ e abra o jogo de novo.')

assets_apk = libs_apk = None
ignored = {}
for name in cands:
    path = os.path.join(HERE, name)
    try:
        z = zipfile.ZipFile(path)
    except (OSError, zipfile.BadZipFile):
        out('ignorado (nao e um APK valido):', name)
        ignored[name] = stamp(path)
        continue
    names = set(z.namelist())
    has_assets = all(p in names for p in ASSET_REQUIRED)
    has_libs = all(p in names for p in LIB_REQUIRED)
    if (has_assets or has_libs) and not is_game(z):
        out('ignorado (nao e o Dwarf Journey):', name)
        ignored[name] = stamp(path)
    elif has_assets and not assets_apk:
        assets_apk = name
    elif has_libs and not libs_apk:
        libs_apk = name
    elif not (has_assets or has_libs):
        ignored[name] = stamp(path)
    z.close()
    if has_assets and has_libs and assets_apk == name and not libs_apk:
        libs_apk = name  # APK unico completo
    if assets_apk and libs_apk:
        break

if not assets_apk:
    die('nao achei o APK com os dados do jogo (base.apk do Dwarf Journey).')
if not libs_apk:
    die('nao achei o APK com as bibliotecas arm64-v8a (split_config.arm64_v8a.apk).\n'
        '  Copie o bundle inteiro; so o base.apk nao basta. Versao 64 bits (arm64-v8a) e obrigatoria.')
used = {n: stamp(os.path.join(HERE, n)) for n in {assets_apk, libs_apk}}
for n in used:
    ignored.pop(n, None)
for n in cands:
    if n not in used and n not in ignored:
        ignored[n] = stamp(os.path.join(HERE, n))
out('assets:', assets_apk, '(%.0f MB)' % (os.path.getsize(os.path.join(HERE, assets_apk)) / 1e6))
out('bibliotecas:', libs_apk, '(%.0f MB)' % (os.path.getsize(os.path.join(HERE, libs_apk)) / 1e6))


def save_mark():
    json.dump({'assets_apk': assets_apk, 'libs_apk': libs_apk, 'used': used, 'ignored': ignored}, open(MARK, 'w'))


mark = load_mark()
if mark.get('used') == used and used_ok(mark) and os.path.isfile(os.path.join(HERE, 'lib', 'libunity.so')):
    save_mark()
    out('jogo ja preparado; APKs extras ignorados.')
    sys.exit(0)

zl = zipfile.ZipFile(os.path.join(HERE, libs_apk))
unity = zl.read('lib/arm64-v8a/libunity.so')
if TESTED_UNITY not in unity:
    out('aviso: versao da Unity diferente da testada (%s); pode nao funcionar.' % TESTED_UNITY.decode())
del unity
za = zl if assets_apk == libs_apk else zipfile.ZipFile(os.path.join(HERE, assets_apk))

lib_members = [i for i in zl.infolist() if not i.is_dir() and i.filename.startswith('lib/arm64-v8a/')
               and i.filename.endswith('.so') and not any(s in i.filename for s in SKIP_LIBS)]
asset_members = [i for i in za.infolist() if not i.is_dir() and i.filename.startswith('assets/')
                 and not i.filename.startswith('assets/dexopt/')]
total = sum(i.file_size for i in lib_members + asset_members)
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
for zf, members in ((zl, lib_members), (za, asset_members)):
    for i in members:
        if i.filename.startswith('lib/'):
            dest = os.path.join(tmp_lib, os.path.basename(i.filename))
        else:
            rel = os.path.normpath(i.filename[len('assets/'):])
            if rel.startswith('..') or os.path.isabs(rel):
                continue
            dest = os.path.join(tmp_assets, rel)
            os.makedirs(os.path.dirname(dest), exist_ok=True)
        with zf.open(i) as s, open(dest, 'wb') as d:
            shutil.copyfileobj(s, d, 1024 * 1024)
        done += i.file_size
        pct = int(done * 100 / max(total, 1))
        if pct >= last + 10:
            last = pct - pct % 10
            out('  %3d%%' % last)
zl.close()
if za is not zl:
    za.close()

for name, tmp in (('lib', tmp_lib), ('assets', tmp_assets)):
    final = os.path.join(HERE, name)
    shutil.rmtree(final, ignore_errors=True)
    os.rename(tmp, final)

for name in ignored:
    out('aviso: outro APK na pasta foi ignorado:', name)
for d in ('reports', 'home', 'userdata'):
    os.makedirs(os.path.join(HERE, d), exist_ok=True)
save_mark()
out('pronto! (deixe os APKs nesta pasta: o jogo le dados do APK base) abrindo o jogo...')
