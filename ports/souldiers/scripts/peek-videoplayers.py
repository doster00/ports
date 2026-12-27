# WSL: lista os VideoPlayer dos bundles e cenas do jogo (renderMode, targetCameraAlpha, RT, url)
import sys, os, glob, UnityPy
root = sys.argv[1]
files = glob.glob(os.path.join(root, "StreamingAssets/aa/StandaloneWindows64/*.bundle"))
for f in files:
    try:
        env = UnityPy.load(f)
    except Exception as ex:
        continue
    for o in env.objects:
        if o.type.name != "VideoPlayer": continue
        t = o.read_typetree()
        keep = {k: v for k, v in t.items() if any(s in k for s in ("RenderMode", "Alpha", "Url", "TargetTexture", "AspectRatio", "Source", "PlayOnAwake", "SkipOnDrop", "WaitForFirst"))}
        print(os.path.basename(f), o.path_id, keep, flush=True)
