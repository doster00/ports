"""Acha shaders de troca de paleta e as texturas/atlas que eles amostram. uso: palette.py <StandaloneWindows64>"""
import sys, glob, os, UnityPy, collections, re
from concurrent.futures import ProcessPoolExecutor
def scan(f):
    env = UnityPy.load(open(f, 'rb').read()); out = []; cab = None
    for o in env.objects:
        sf = o.assets_file; cab = sf.name
        n = o.type.name
        def ref(p):
            i = p['m_FileID']; return (sf.name.lower() if i == 0 else sf.externals[i-1].path.split('/')[-1].lower(), p['m_PathID'])
        if n == 'Shader':
            t = o.read_typetree(); pf = t['m_ParsedForm']
            out.append(('S', (sf.name.lower(), o.path_id), pf['m_Name'], [(p['m_Name'], p['m_Type']) for p in pf['m_PropInfo']['m_Props']]))
        elif n == 'Material':
            t = o.read_typetree(); out.append(('M', (sf.name.lower(), o.path_id), t['m_Name'], ref(t['m_Shader']), [(k, ref(v['m_Texture'])) for k, v in t['m_SavedProperties']['m_TexEnvs']], t['m_ShaderKeywords']))
        elif n == 'SpriteRenderer':
            t = o.read_typetree(); out.append(('R', [ref(m) for m in t['m_Materials']], ref(t['m_Sprite'])))
        elif n == 'Texture2D':
            t = o.read_typetree(); out.append(('T', (sf.name.lower(), o.path_id), t['m_Name'], t['m_Width'], t['m_Height'], t['m_TextureFormat'], os.path.basename(f)[:8]))
        elif n == 'Sprite':
            t = o.read_typetree(); out.append(('P', (sf.name.lower(), o.path_id), t['m_Name'], ref(t['m_RD']['texture'])))
    return out
if __name__ == '__main__':
    fs = glob.glob(sys.argv[1] + '/*.bundle'); A = []
    with ProcessPoolExecutor(6) as p:
        for r in p.map(scan, sorted(fs, key=os.path.getsize, reverse=True), chunksize=2): A += r
    import pickle; pickle.dump(A, open(os.path.expanduser('~/gk/so-refs.pkl'), 'wb'))
    S = {a[1]: a for a in A if a[0] == 'S'}; M = {a[1]: a for a in A if a[0] == 'M'}; T = {a[1]: a for a in A if a[0] == 'T'}; P = {a[1]: a for a in A if a[0] == 'P'}
    use = collections.Counter(M[m][3] for a in A if a[0] == 'R' for m in a[1] if m in M)
    for k, v in use.most_common(40): print(v, S[k][2] if k in S else k, [x[0] for x in S[k][3]][:22] if k in S else '')
    print('--- shaders com paleta/swap'); 
    for s in S.values():
        if re.search('swap|palet|lut|ramp|index', s[2] + ' '.join(x[0] for x in s[3]), re.I): print(s[2], s[3])
