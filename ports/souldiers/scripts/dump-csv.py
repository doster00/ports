# WSL: extrai os TextAsset com '~' (CSV de localizacao) dos bundles do jogo para uma pasta (so para teste local; nao distribuir)
import sys, os, glob, UnityPy
root, out = sys.argv[1:3]; os.makedirs(out, exist_ok=True); n = 0
for f in glob.glob(os.path.join(root, "StreamingAssets/aa/StandaloneWindows64/*.bundle")) + glob.glob(os.path.join(root, "*.assets")):
    try: env = UnityPy.load(f)
    except Exception: continue
    for o in env.objects:
        if o.type.name != "TextAsset": continue
        d = o.read(); b = d.m_Script.encode("utf-8", "surrogateescape") if isinstance(d.m_Script, str) else bytes(d.m_Script)
        if b.count(b"~") > 50 and b"\r\n" in b:
            p = os.path.join(out, f"{d.m_Name}_{o.path_id & 0xffffffff}.csv"); open(p, "wb").write(b); n += 1; print(p, len(b), flush=True)
print("total", n)
