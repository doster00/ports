"""Custo de cada grupo pre-carregado: fecha as dependencias do catalog.json e soma texturas/malhas/etc. de assets.tsv.
uso: closure.py <catalog.json> <assets.tsv> [rotulo-ou-guid ...]"""
import sys, json, base64, struct, collections, re
c = json.load(open(sys.argv[1], encoding='utf8')); ids = [x.replace('\\', '/') for x in c['m_InternalIds']]
def key(d, o):
    t = d[o]; o += 1
    if t in (0, 1):
        n = struct.unpack_from('<i', d, o)[0]; return d[o+4:o+4+n].decode('ascii' if t == 0 else 'utf-16-le')
    if t == 4: return struct.unpack_from('<i', d, o)[0]
    return ('?', t, o)
kd = base64.b64decode(c['m_KeyDataString']); bd = base64.b64decode(c['m_BucketDataString']); ed = base64.b64decode(c['m_EntryDataString'])
n = struct.unpack_from('<i', bd)[0]; p = 4; keys = []; buckets = []
for _ in range(n):
    o, m = struct.unpack_from('<2i', bd, p); p += 8; buckets.append(struct.unpack_from('<%di' % m, bd, p)); p += 4*m; keys.append(key(kd, o))
en = [struct.unpack_from('<7i', ed, 4+28*i) for i in range(struct.unpack_from('<i', ed)[0])]
K = dict(zip(keys, range(n)))
R = collections.defaultdict(lambda: collections.Counter()); big = collections.defaultdict(list)
for l in open(sys.argv[2], encoding='utf8'):
    f = l.rstrip('\n').split('\t'); R[f[0]][f[1]] += int(f[3])
    if f[1] == 'Texture2D': big[f[0]].append((int(f[3]), f[2]))
def bundles(k):
    s = set()
    for e in buckets[K[k]]:
        i, prov, dep = en[e][:3]
        if dep >= 0: s |= {ids[en[x][0]].split('/')[-1][:8] for x in buckets[dep]}
    return s
def show(name, s):
    t = collections.Counter()
    for b in s: t.update(R[b])
    top = sorted((x for b in s for x in big[b]), reverse=True)[:6]
    print(f'{name[:60]:60} bundles {len(s):4}', {a: round(v/1e6, 1) for a, v in t.most_common(5)}, [(x[1][:40], round(x[0]/1e6, 1)) for x in top])
if __name__ == '__main__':
    print('rotulos:', [k for k in keys if isinstance(k, str) and re.fullmatch(r'[A-Z_]{3,30}', k)])
    tot = set()
    for k in sys.argv[3:]:
        if k in K: s = bundles(k); show(k, s); tot |= s
        else: print('sem chave', k)
    show('TOTAL', tot)
