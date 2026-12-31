import UnityPy, sys, collections, re
env = UnityPy.load(sys.argv[1]); sz = collections.Counter(); g = collections.Counter(); gn = collections.Counter(); big = []
for o in env.objects:
    sz[o.type.name] += o.byte_size
    if o.type.name == 'Texture2D':
        d = o.read(); k = (re.match(r'[A-Za-z]+', d.m_Name) or [''])[0]; g[k] += o.byte_size; gn[k] += 1
    if o.type.name == 'Mesh': big.append(o.byte_size)
print([(k, v >> 20) for k, v in sz.most_common(10)]); print([(k, v >> 20, gn[k]) for k, v in g.most_common(45)])
big.sort(reverse=True); print('mesh', len(big), sum(big) >> 20, big[:5], big[len(big)//2])
n=0
for o in env.objects:
    if o.type.name == 'Mesh' and o.byte_size > 300000 and n < 3:
        n += 1; t = o.read_typetree(); print(t['m_Name'], o.byte_size, {k: (len(v) if hasattr(v, '__len__') else v) for k, v in t.items()}, t['m_VertexData']['m_VertexCount'], [c for c in t['m_VertexData']['m_Channels'] if c['dimension']], t['m_IsReadable'])
