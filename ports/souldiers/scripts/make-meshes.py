"""WSL: gera src/meshes.json (m_IsReadable=1 nas malhas de cenario largas, para o SoPerf ordenar por coluna) e confere se os quads se sobrepoem.
uso: ~/gk/venv/bin/python3 make-meshes.py"""
import UnityPy, glob, os, json, collections
import numpy as np
from multiprocessing import Pool
G = os.path.expanduser('~/gk/souldiers-gog/Souldiers_Data'); S = '/mnt/d/Projetos/ports/souldiers'
def one(f):
    out = []
    for o in UnityPy.load(f).objects:
        if o.type.name != 'Mesh': continue
        t = o.read_typetree(); s = t['m_SubMeshes']; e = t['m_LocalAABB']['m_Extent']
        if len(s) != 1 or s[0]['indexCount'] <= 3000 or max(e['x'], e['y']) * 2 <= 100: continue
        n = t['m_VertexData']['m_VertexCount']; d = np.frombuffer(bytes(t['m_VertexData']['m_DataSize']), np.uint8)
        st = len(d) // n; p = d[:n * st].reshape(n, st)[:, :12].copy().view(np.float32).reshape(n, 3)
        ix = np.frombuffer(bytes(t['m_IndexBuffer']), np.uint16); topo = s[0]['topology']
        r = [os.path.basename(f), t['m_Name'], topo, s[0]['indexCount']]
        if topo == 2:
            q = p[ix.reshape(-1, 4)][:, :, :2]; a = q.min(1); b = q.max(1); w = b - a
            pos = np.round(a, 2); same = len(np.unique(pos, axis=0)) == len(pos)
            r += [len(np.unique(np.round(w, 2), axis=0)), same, [float(x) for x in w.max(0)]]
            gx = np.unique(pos[:, 0]); gy = np.unique(pos[:, 1])
            r += [float(np.diff(gx).min()) if len(gx) > 1 else 99, float(np.diff(gy).min()) if len(gy) > 1 else 99]
        out.append(r)
    return out
if __name__ == '__main__':
    fs = glob.glob(G + '/StreamingAssets/aa/**/*.bundle', recursive=True)
    with Pool(6) as p: r = [x for l in p.imap_unordered(one, fs, 8) for x in l]
    print(len(r), 'topologias', collections.Counter(x[2] for x in r))
    q = [x for x in r if x[2] == 2]
    print('tamanhos por malha', collections.Counter(x[4] for x in q), 'posicoes unicas', collections.Counter(x[5] for x in q), 'tamanho max', collections.Counter(tuple(np.round(x[6], 2)) for x in q).most_common(8))
    bad = [x for x in q if x[7] < x[6][0] - .05 or x[8] < x[6][1] - .05]
    print('passo menor que o quad (sobreposicao possivel):', len(bad)); [print(x) for x in bad[:12]]
    esc = lambda n: ''.join('[' + c + ']' if c in '[]*?' else c for c in n)
    ed = [{'file': 'StreamingAssets/aa/*/' + f, 'class': 'Mesh', 'name': esc(n), 'set': {'m_IsReadable': True}} for f, n in sorted({(x[0], x[1]) for x in q})]
    json.dump({'about': 'wide scenery meshes readable at load: SoPerf sorts them by column and frees the copy', 'steps': {'meshes': ed}}, open(S + '/src/meshes.json', 'w', newline='\n'), indent=0)
    print(len(ed), 'edicoes')
