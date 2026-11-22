#!/usr/bin/env python3
"""Prepara o port do Cuphead Lite (Construct 2 / HTML5) a partir do APK.

Uso (dentro da pasta CupheadLite):
    python3 setup.py                     # procura *.apk aqui ou na pasta acima
    python3 setup.py /caminho/cuphead-lite.apk

Extrai assets/www para game/www, troca cordova.js pelo stub e injeta o mapa gamepad->teclado.
Nada do jogo vem no pacote. Grava o relatorio em setup.log.
"""
import glob, os, re, shutil, sys, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
LOG = open(os.path.join(HERE, 'setup.log'), 'w')


def out(*a):
    s = ' '.join(str(x) for x in a)
    print(s)
    LOG.write(s + '\n')
    LOG.flush()


def die(msg):
    out('ERRO:', msg)
    sys.exit(1)


args = sys.argv[1:]
cands = args or glob.glob(os.path.join(HERE, '*.apk')) + glob.glob(os.path.join(HERE, '..', '*.apk'))
apk = next((c for c in cands if os.path.isfile(c)), None)
if not apk:
    die('APK nao encontrado. Coloque o Cuphead-LITE-*.apk nesta pasta ou passe o caminho.')
out('APK:', apk, '(%.1f MB)' % (os.path.getsize(apk) / 1e6))

z = zipfile.ZipFile(apk)
names = z.namelist()
if 'assets/www/c2runtime.js' not in names:
    die('assets/www/c2runtime.js ausente: este APK nao e um export Construct 2.')

www = os.path.join(HERE, 'game', 'www')
if os.path.isdir(www):
    shutil.rmtree(www)
cnt = 0
for n in names:
    if n.startswith('assets/www/') and not n.endswith('/'):
        dest = os.path.join(HERE, 'game', n[len('assets/'):])
        os.makedirs(os.path.dirname(dest), exist_ok=True)
        with z.open(n) as s, open(dest, 'wb') as d:
            shutil.copyfileobj(s, d)
        cnt += 1
out('assets/www extraidos: %d arquivos' % cnt)

# plugins Cordova nativos nao existem aqui: cordova.js -> stub; gamepad -> teclado
for f in ('cordova-stub.js', 'gamepad-keys.js'):
    shutil.copy2(os.path.join(HERE, 'shim', f), os.path.join(www, f))
idx = os.path.join(www, 'index.html')
html = open(idx, encoding='utf-8-sig').read()
new, k = re.subn(r'<script src="cordova\.js"></script>',
                 '<script src="cordova-stub.js"></script>\n\t<script src="gamepad-keys.js"></script>', html)
if k != 1:
    die('nao achei <script src="cordova.js"> no index.html (APK diferente do esperado)')
# console do WebKit -> launch.log (stdout do cog)
open(idx, 'w', encoding='utf-8').write(new)
out('index.html ajustado (cordova-stub + gamepad-keys)')

m = z.read('AndroidManifest.xml') if 'AndroidManifest.xml' in names else b''
pk = re.findall(rb'[a-z][a-z0-9_]*(?:\.[a-z][a-z0-9_]*){2,}', m.replace(b'\x00', b''))
if pk:
    out('pacote (provavel):', pk[0].decode())

# gamecontrollerdb opcional, copiado de qualquer port irmao
cdir = os.path.join(HERE, 'controls')
os.makedirs(cdir, exist_ok=True)
db = next(iter(glob.glob(os.path.join(HERE, '..', '*', 'controls', 'gamecontrollerdb.txt'))), None)
if db:
    shutil.copy2(db, cdir)
else:
    open(os.path.join(cdir, 'gamecontrollerdb.txt'), 'a').close()
for d in ('reports', 'home', 'userdata'):
    os.makedirs(os.path.join(HERE, d), exist_ok=True)
for f in os.listdir(HERE):
    if f.endswith(('.sh', '.py')):
        os.chmod(os.path.join(HERE, f), 0o755)
out('\nPronto. Proximo passo (uma vez): bash install-engine.sh ; depois: bash ./launch.sh; tail -60 launch.log')
