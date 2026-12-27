"""Soma bytes por classe Unity nos arquivos serializados (CAB) de um bundle UnityFS (formato 22, com ou sem type tree).
Descomprime só os blocos do cabeçalho de cada CAB. Só lê. Uso: python scene_classes.py <bundle> [n maiores CABs]"""
import struct, sys, collections, bisect
sys.argv, args = sys.argv[:1], sys.argv[1:]
exec(open(__file__.replace('scene_classes.py', 'bundle_nodes.py')).read().split('args = sys.argv')[0])
CLS = {1:'GameObject',4:'Transform',21:'Material',23:'MeshRenderer',28:'Texture2D',33:'MeshFilter',43:'Mesh',48:'Shader',49:'TextAsset',
 50:'Rigidbody2D',58:'CircleCollider2D',60:'PolygonCollider2D',61:'BoxCollider2D',66:'CompositeCollider2D',68:'EdgeCollider2D',70:'CapsuleCollider2D',
 74:'AnimationClip',82:'AudioSource',83:'AudioClip',91:'AnimatorController',95:'Animator',104:'RenderSettings',114:'MonoBehaviour',115:'MonoScript',
 128:'Font',157:'LightmapSettings',198:'ParticleSystem',199:'ParticleSystemRenderer',212:'SpriteRenderer',213:'Sprite',222:'CanvasRenderer',
 223:'Canvas',224:'RectTransform',225:'CanvasGroup',1839:'?',156:'TerrainData',483693784:'TilemapRenderer',1742807556:'Grid',
 19719996:'TilemapCollider2D',13901:'?',1971053207:'?',687078895:'SpriteAtlas',212:'SpriteRenderer',120:'LineRenderer',96:'TrailRenderer',
 1660057539:'SceneRoots',310:'UnityConnectSettings',1953259897:'TerrainLayer',73398921:'VFXRenderer',290:'AssetBundle',142:'AssetBundle',
 1839735485:'Tilemap',41386430:'?',2083052967:'?',1742807556:'GridLayout',137:'SkinnedMeshRenderer',195:'NavMeshAgent',108:'Light',20:'Camera'}
full = open(args[0], 'rb').read()
o = full.index(b'\0') + 1; fmt = struct.unpack_from('>I', full, o)[0]; o += 4
for _ in range(2): o = full.index(b'\0', o) + 1
size, csz, usz, flags = struct.unpack_from('>qIII', full, o); o += 20
if fmt >= 7: o = (o + 15) & ~15
bi = full[-csz:] if flags & 0x80 else full[o:o + csz]
data0 = o + csz if not flags & 0x80 else o
if fmt >= 7 and flags & 0x200: data0 = (data0 + 15) & ~15
raw = bi if flags & 0x3f == 0 else lz4(bi, usz)
n = struct.unpack_from('>i', raw, 16)[0]; q = 20; blocks = []; uo = 0; co = data0
for _ in range(n):
    u, c, fl = struct.unpack_from('>IIH', raw, q); q += 10; blocks.append((uo, co, u, c, fl & 0x3f)); uo += u; co += c
nn = struct.unpack_from('>i', raw, q)[0]; q += 4; nodes_ = []
for _ in range(nn):
    off, sz, fl = struct.unpack_from('>qqI', raw, q); q += 20
    e = raw.index(b'\0', q); nodes_.append((raw[q:e].decode(), off, sz)); q = e + 1
starts = [b[0] for b in blocks]; cache = {}
def blk(i):
    if i not in cache:
        uo, co, u, c, k = blocks[i]; cache[i] = full[co:co + c] if k == 0 else lz4(full[co:co + c], u)
    return cache[i]
def read(off, ln):
    out = bytearray(); i = bisect.bisect_right(starts, off) - 1
    while len(out) < ln:
        b = blk(i); s = off + len(out) - blocks[i][0]; out += b[s:s + ln - len(out)]; i += 1
    return bytes(out)
top = int(args[1]) if len(args) > 1 else 3
for name, off, sz in sorted([x for x in nodes_ if not '.' in x[0]], key=lambda x: -x[2])[:top]:
    h = read(off, 64); d_end = struct.unpack_from('>I', h, 20)[0] + 48
    d = read(off, d_end + 16); E = '<' if d[16] == 0 else '>'; p = 48
    def r(f):
        global p; v = struct.unpack_from(E + f, d, p)[0]; p += struct.calcsize(f); return v
    e = d.index(b'\0', p); p = e + 1; r('I'); tt = d[p]; p += 1; nt = r('i'); types = []
    for _ in range(nt):
        cid = r('i'); p += 1; r('h')
        if cid == 114: p += 16
        p += 16
        if tt:
            nc = r('i'); sb = r('i'); p += nc * 32 + sb; dc = r('i'); p += 4 * dc
        types.append(cid)
    no = r('i'); byc = collections.Counter(); cnt = collections.Counter()
    for _ in range(no):
        p = (p + 3) & ~3; r('q'); r('Q'); s = r('I'); ti = r('i')
        c = types[ti]; byc[c] += s; cnt[c] += 1
    print('== %s %.1f MB, %d objetos' % (name, sz / 1e6, no))
    for c, b in byc.most_common(10): print('   %-22s %7.1f MB  %7d objetos' % (CLS.get(c, str(c)), b / 1e6, cnt[c]))
