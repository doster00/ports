# inventory.py PASTA...: arquivos que o .gitignore do repositório de ports deixaria entrar (tamanho total e maiores)
import os, sys, fnmatch
IGN_EXT = ['*.apk','*.xapk','*.apks','*.obb','*.iso','*.rvz','*.wbfs','*.xci','*.nsp','*.pck','*.droid','*.win','*.unity3d',
           '*.assets','*.bundle','*.bank','*.so','*.so.*','*.dll','*.exe','*.zip','*.7z','*.rar','*.img','*.log']
IGN_DIR = {'gamedata','runtime','game','gen','third_party','__pycache__'}
for root in sys.argv[1:]:
    files = []
    for dp, dns, fns in os.walk(root):
        dns[:] = [d for d in dns if d not in IGN_DIR]
        for f in fns:
            if any(fnmatch.fnmatch(f, p) for p in IGN_EXT): continue
            p = os.path.join(dp, f)
            try: files.append((os.path.getsize(p), os.path.relpath(p, root)))
            except OSError: pass
    tot = sum(s for s, _ in files)
    print(f'=== {root}: {len(files)} arquivos, {tot/1e6:.1f} MB')
    for s, p in sorted(files, reverse=True)[:8]:
        print(f'   {s/1e6:8.2f} MB  {p}')
