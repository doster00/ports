"""Detecta texturas-indice (paleta) pelo conteudo: paleta[linha 0][vermelho] == cor do pixel. O shader PAL usa so vermelho e alfa.
uso: indextex.py <StandaloneWindows64 original> <saida.tsv>"""
import sys, glob, os, UnityPy, numpy as np
from concurrent.futures import ProcessPoolExecutor
def texs(f):
    for o in UnityPy.load(open(f, 'rb').read()).objects:
        if o.type.name != 'Texture2D': continue
        t = o.read(); k = int(t.m_TextureFormat)
        if k not in (3, 4): continue
        raw = bytes(t.image_data) if not t.m_StreamData or not t.m_StreamData.path else bytes(t.get_image_data())
        if raw: yield o, t, np.frombuffer(raw, np.uint8)[:t.m_Width * t.m_Height * k].reshape(-1, k)
def pals(f): return [(t.m_Name, d.reshape(t.m_Height, 256, 3)) for o, t, d in texs(f) if t.m_Name.endswith('_Palette') and t.m_Width == 256]
def scan(a):
    f, PP = a; out = []; b = os.path.basename(f)[:8]
    for o, t, d in texs(f):
        if d.shape[1] != 4 or t.m_Name.endswith('_Palette'): continue
        al = d[:, 3]; v = d[al > 0][:, :3]
        if not len(v): continue
        best = max(((float((p[r][v[:, 0]] == v).all(1).mean()), n, r) for n, p in PP for r in (0, len(p) - 1)), default=(0, '', 0))
        s = v.astype(np.int32); c = np.unique(s[:, 0] << 16 | s[:, 1] << 8 | s[:, 2]); inj = len(c) == len(np.unique(c >> 16))
        out.append((b, t.m_Name, t.m_Width, t.m_Height, round(best[0], 4), best[1], best[2], len(c), int(inj), round(float(((al > 0) & (al < 255)).mean()), 4)))
    return out
if __name__ == '__main__':
    fs = sorted(glob.glob(sys.argv[1] + '/*.bundle'), key=os.path.getsize, reverse=True); R = []; PP = {}
    with ProcessPoolExecutor(6) as p:
        for r in p.map(pals, fs, chunksize=4): PP.update(r)
        print(len(PP), 'paletas', sorted(PP))
        for r in p.map(scan, [(f, list(PP.items())) for f in fs], chunksize=2): R += r
    open(sys.argv[2], 'w', encoding='utf8').write('\n'.join('\t'.join(map(str, r)) for r in R))
    px = lambda L: round(sum(r[2] * r[3] for r in L) / 1e6, 1)
    g = [r for r in R if r[4] >= .9]; m = [r for r in R if .3 < r[4] < .9]; print('indice', len(g), px(g), 'Mpx; duvida', len(m), px(m), 'Mpx; todas', len(R), px(R))
    for r in sorted(g, key=lambda r: -r[2] * r[3])[:60]: print(r)
    print('DUVIDA'); [print(r) for r in sorted(m, key=lambda r: -r[2] * r[3])[:50]]
