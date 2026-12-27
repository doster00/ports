"""Inventario de memoria dos bundles: texturas, sons, animacoes. uso: assets.py <StreamingAssets/aa/StandaloneWindows64> <saida.tsv>"""
import sys, glob, os, UnityPy
from concurrent.futures import ProcessPoolExecutor
def scan(f):
    b = os.path.basename(f)[:8]; out = []
    for o in UnityPy.load(open(f, "rb").read()).objects:
        n = o.type.name
        try:
            if n == "Texture2D":
                t = o.read_typetree(); out.append((b, n, t["m_Name"], t["m_CompleteImageSize"] if "m_CompleteImageSize" in t else 0, f'{t["m_Width"]}x{t["m_Height"]}', t["m_TextureFormat"], int(t["m_IsReadable"]), t["m_MipCount"], t["m_TextureSettings"]["m_FilterMode"]))
            elif n == "AudioClip":
                t = o.read_typetree(); pcm = int(t["m_Length"] * t["m_Frequency"] * t["m_Channels"] * 2)
                out.append((b, n, t["m_Name"], pcm, t["m_LoadType"], t["m_CompressionFormat"], int(t["m_PreloadAudioData"]), round(t["m_Length"], 1), t["m_Resource"]["m_Size"]))
            else: out.append((b, n, "", o.byte_size))
        except Exception as e: out.append((b, n, "ERRO " + str(e)[:60], o.byte_size))
    return out
if __name__ == "__main__":
    fs = sorted(glob.glob(sys.argv[1] + "/*.bundle"), key=os.path.getsize, reverse=True)
    with ProcessPoolExecutor(6) as p, open(sys.argv[2], "w") as w:
        for r in p.map(scan, fs, chunksize=4):
            for x in r: w.write("\t".join(map(str, x)) + "\n")
