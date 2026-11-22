#!/usr/bin/env python3
"""Prepara o Skul: The Hero Slayer a partir do APK do usuario (chamado pelo launch.sh na primeira execucao).

O usuario coloca o APK (qualquer nome .apk) dentro desta pasta. Este script:
  - confere se o APK e um jogo Unity/IL2CPP para arm64 (libunity, libil2cpp, libmain, global-metadata.dat)
  - le a versao da Unity em libunity.so e escolhe o loader certo (grava em .loader):
        Unity 2022 ou mais nova -> unity6-gles3 ; mais antiga -> smq-loader
  - extrai lib/arm64-v8a/*.so -> lib/ e assets/ -> assets/
  - grava em .setup-ok qual APK foi usado; um APK novo na pasta refaz a preparacao

Uso:
    python3 setup.py            # prepara (relatorio em setup.log)
    python3 setup.py --check    # sai 0 se ja esta preparado
    python3 setup.py --apk      # mostra o nome do APK preparado (o launch.sh passa ao adaptador)
    python3 setup.py --loader   # mostra o loader escolhido (o run-native.sh usa)
    python3 setup.py --videos   # (opcional) extrai videos MP4 dos .resource para videos/
"""
import glob, json, os, re, shutil, sys, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
MARK = os.path.join(HERE, '.setup-ok')
LOADER_FILE = os.path.join(HERE, '.loader')
# o que todo jogo Unity/IL2CPP Android arm64 precisa ter
REQUIRED = [
    'lib/arm64-v8a/libmain.so', 'lib/arm64-v8a/libunity.so', 'lib/arm64-v8a/libil2cpp.so',
    'assets/bin/Data/Managed/Metadata/global-metadata.dat',
]
# arquivos que precisam existir depois de preparado (nomes ja no destino, sem o prefixo do APK)
READY = ('lib/libunity.so', 'lib/libil2cpp.so', 'lib/libmain.so',
         'assets/bin/Data/Managed/Metadata/global-metadata.dat')


def unity_version(blob):
    """Versao da Unity gravada em libunity.so (ex.: 2022.3.62f2, 6000.0.23f1, 2019.4.40f1)."""
    found = [m.decode() for m in re.findall(rb'(?<![0-9.])((?:20[12]\d|6000)\.\d+\.\d+[abfp]\d+)', blob)]
    finals = [v for v in found if re.search(r'f\d+$', v)]   # o binario tambem cita versoes alfa antigas (ex.: 2018.3.0a1)
    pool = finals or found
    return max(pool, key=lambda v: [int(x) for x in re.findall(r'\d+', v)]) if pool else ''


def pick_loader(unity_version):
    """Unity 2022+ (inclui 6000.x) -> unity6-gles3; mais antiga -> smq-loader (testado em 2017 e 2021)."""
    m = re.match(r'(\d+)\.', unity_version or '')
    return 'unity6-gles3' if m and int(m.group(1)) >= 2022 else 'smq-loader'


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
    return all(os.path.isfile(os.path.join(HERE, p)) for p in READY)


def extract_videos(log=print):
    """Cutscenes: o jogo guarda os videos MP4 (H.264) dentro dos *.resource da Unity, sem nome de arquivo.
    Procura cada MP4 (caixas ftyp/moov/mdat), grava em videos/<duracao_ms>_<n>.mp4 e lista em videos/index.txt
    ("duracao_ms arquivo"); o adaptador acha o video da cutscene pela duracao do VideoClip."""
    import mmap, struct
    data_dir = os.path.join(HERE, 'assets', 'bin', 'Data')
    out_dir = os.path.join(HERE, 'videos')
    tmp_dir = out_dir + '.new'
    shutil.rmtree(tmp_dir, ignore_errors=True)
    os.makedirs(tmp_dir)
    sources = sorted(glob.glob(os.path.join(data_dir, '*.resource'))) + [os.path.join(data_dir, 'datapack.unity3d')]
    index, n = [], 0
    for src in sources:
        if not os.path.isfile(src) or os.path.getsize(src) < 8192:
            continue
        with open(src, 'rb') as fh, mmap.mmap(fh.fileno(), 0, access=mmap.ACCESS_READ) as mm:
            pos = 0
            while True:
                i = mm.find(b'ftyp', pos)
                if i < 4:
                    break
                start, p, boxes = i - 4, i - 4, []
                while p + 8 <= len(mm):
                    size = struct.unpack('>I', mm[p:p + 4])[0]
                    typ = bytes(mm[p + 4:p + 8])
                    if size == 1:
                        size = struct.unpack('>Q', mm[p + 8:p + 16])[0]
                    elif size == 0:
                        size = len(mm) - p
                    if size < 8 or p + size > len(mm) or not all(32 <= c < 127 for c in typ):
                        break
                    if typ == b'ftyp' and boxes:
                        break  # comeca outro video
                    boxes.append(typ)
                    p += size
                    if b'moov' in boxes and b'mdat' in boxes:
                        break
                pos = max(p, i + 4)
                if not (b'moov' in boxes and b'mdat' in boxes) or p - start < 4096:
                    continue
                blob = mm[start:p]
                k = blob.find(b'mvhd')
                if k < 0:
                    continue
                ver = blob[k + 4]
                if ver == 1:
                    ts, dur = struct.unpack('>IQ', blob[k + 24:k + 36])
                else:
                    ts, dur = struct.unpack('>II', blob[k + 16:k + 24])
                ms = int(round(dur * 1000.0 / ts)) if ts else 0
                n += 1
                name = '%d_%d.mp4' % (ms, n)
                with open(os.path.join(tmp_dir, name), 'wb') as o:
                    o.write(blob)
                index.append((ms, name))
    with open(os.path.join(tmp_dir, 'index.txt'), 'w') as o:
        for ms, name in sorted(index):
            o.write('%d %s\n' % (ms, name))
    shutil.rmtree(out_dir, ignore_errors=True)
    os.rename(tmp_dir, out_dir)
    log('videos das cutscenes: %d arquivos em videos/' % len(index))
    return len(index)


if '--videos' in sys.argv:
    sys.exit(0 if extract_videos() else 1)
if '--check' in sys.argv:
    sys.exit(0 if check() else 1)
if '--apk' in sys.argv:
    print(load_mark().get('apk', ''))
    sys.exit(0)
if '--loader' in sys.argv:
    try:
        print(open(LOADER_FILE).read().strip())
    except OSError:
        lib = os.path.join(HERE, 'lib', 'libunity.so')
        print(pick_loader(unity_version(open(lib, 'rb').read())) if os.path.isfile(lib) else 'smq-loader')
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


# ---- APK: o mais recente da pasta que for o Skul: The Hero Slayer
cands = sorted(apks(), key=lambda n: os.path.getmtime(os.path.join(HERE, n)), reverse=True)
if not cands:
    die('nenhum APK encontrado. Copie o APK do Skul: The Hero Slayer para a pasta\n'
        '  roms/ports/skul/ e abra o jogo de novo.')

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
        out('ignorado (nao e um jogo Unity/IL2CPP para arm64):', name)
        LOG.write('  faltando: %s\n' % ', '.join(missing))
        ignored[name] = stamp(path)
        z.close()
        continue
    apk = name
    break
if not apk:
    die('nenhum APK desta pasta e um jogo Unity/IL2CPP Android com arm64-v8a (veja o setup.log).')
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

unity_ver = unity_version(z.read('lib/arm64-v8a/libunity.so'))
loader = pick_loader(unity_ver)
out('Unity %s -> loader %s' % (unity_ver or 'desconhecida', loader))
if not unity_ver:
    out('aviso: nao consegui ler a versao da Unity; usando o loader padrao (%s).' % loader)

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
open(LOADER_FILE, 'w').write(loader + '\n')
save_mark()
out('pronto! (deixe o APK nesta pasta: o jogo le dados dele) abrindo o jogo...')
