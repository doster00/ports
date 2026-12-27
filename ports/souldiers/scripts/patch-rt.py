"""Ajusta campos de RenderTextures nos bundles ja convertidos (teste rapido no aparelho; no pacote o mesmo vai em src/rendertex.json).
Uso: patch-rt.py <aa/StandaloneWindows64 convertido> <saida> [--json src/rendertex.json]
Regras (22/12/2026, memoria de GPU no R36S):
  *_ExploredRT (exceto Eraser): m_DepthFormat 0. O mapa explorado e pintado por sprites; o depth de 16 bits so custa 1/3 da RT.
  VideoPlayerUI_AnimeIntro: 1920x1080 -> 640x360 (a tela interna do jogo e 640x360).
"""
import sys, os, glob, json, re, UnityPy

RULES = [
    (re.compile(r"^(?!.*Eraser).*_ExploredRT$"), {"m_DepthFormat": 0}),
    (re.compile(r"^VideoPlayerUI_AnimeIntro$"), {"m_Width": 640, "m_Height": 360}),
]
src, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
plugin = []
# bundles com RenderTexture (experiments/rendertextures.tsv, de UnityPy nos dados do PC): o bundle e comprimido, nomes nao aparecem nos bytes
tsv = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "experiments", "rendertextures.tsv")
hs = {l.split("\t")[0] for l in open(tsv) if any(rx.match(l.split("\t")[1]) for rx, _ in RULES)}
for p in sorted(glob.glob(os.path.join(src, "*.bundle"))):
    if os.path.basename(p) not in hs: continue
    raw = open(p, "rb").read()
    env = UnityPy.load(raw); changed = []
    for o in env.objects:
        if o.type.name != "RenderTexture": continue
        t = o.read_typetree(); n = t.get("m_Name", "")
        for rx, sets in RULES:
            if rx.match(n):
                old = {k: t[k] for k in sets}
                t.update(sets); o.save_typetree(t); changed.append((n, old, sets))
                plugin.append({"file": "StreamingAssets/aa/*/" + os.path.basename(p), "class": "RenderTexture", "name": n, "set": sets})
    if changed:
        data = env.file.save(packer="lz4")
        open(os.path.join(out, os.path.basename(p)), "wb").write(data)
        for n, old, new in changed: print(os.path.basename(p)[:8], n, old, "->", new)
if "--json" in sys.argv:
    j = sys.argv[sys.argv.index("--json") + 1]
    json.dump({"about": "GPU memory on 1 GB: map RTs without depth, intro video RT at 640x360", "steps": {"rendertex": plugin}},
              open(j, "w", newline="\n"), indent=0)
    print("plugin:", j, len(plugin), "entradas")
