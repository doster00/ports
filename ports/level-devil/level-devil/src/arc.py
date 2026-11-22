"""Defold archive (arci v6 + arcd + dmanifest) reader. usage: arc.py DIR OUT  -> extracts every resource to OUT/<url>"""
import os, struct, sys

def lz4_block(src, usize):
    out = bytearray(); i = 0; n = len(src)
    while i < n:
        t = src[i]; i += 1
        ll = t >> 4
        if ll == 15:
            while True:
                b = src[i]; i += 1; ll += b
                if b != 255: break
        out += src[i:i + ll]; i += ll
        if i >= n: break
        off = src[i] | (src[i + 1] << 8); i += 2
        ml = t & 15
        if ml == 15:
            while True:
                b = src[i]; i += 1; ml += b
                if b != 255: break
        ml += 4
        p = len(out) - off
        for k in range(ml): out.append(out[p + k])
    assert len(out) == usize, (len(out), usize)
    return bytes(out)

def varint(b, i):
    v = 0; s = 0
    while True:
        c = b[i]; i += 1; v |= (c & 127) << s; s += 7
        if c < 128: return v, i

def fields(b):
    i = 0; out = []
    try:
        while i < len(b):
            k, i = varint(b, i); f, w = k >> 3, k & 7
            if w == 0: v, i = varint(b, i)
            elif w == 2:
                l, i = varint(b, i); v = b[i:i + l]; i += l
                if len(v) != l: return None
            elif w == 1: v = b[i:i + 8]; i += 8
            elif w == 5: v = b[i:i + 4]; i += 4
            else: return None
            out.append((f, w, v))
    except IndexError:
        return None
    return out

def manifest_urls(m):
    """hash(20 bytes) -> url, found by walking every nested message"""
    res = {}
    def walk(b, depth):
        fs = fields(b)
        if not fs: return
        url = None; h = None
        for f, w, v in fs:
            if w == 2:
                if v[:1] == b'/' and all(32 <= c < 127 for c in v): url = v.decode()
                else:
                    sub = fields(v)
                    if sub and len(sub) == 1 and sub[0][1] == 2 and len(sub[0][2]) == 20 and h is None: h = sub[0][2]
                    if depth < 4: walk(v, depth + 1)
        if url and h: res[h] = url
    walk(m, 0)
    return res

def read(dirname):
    d = open(os.path.join(dirname, 'game.arci'), 'rb').read(); a = open(os.path.join(dirname, 'game.arcd'), 'rb').read()
    ver, pad, ud, cnt, eoff, hoff, hlen = struct.unpack_from('>IIQIIII', d, 0)
    urls = manifest_urls(open(os.path.join(dirname, 'game.dmanifest'), 'rb').read())
    out = []
    for i in range(cnt):
        h = d[hoff + i * 64: hoff + i * 64 + hlen]
        fl, off, size, comp = struct.unpack_from('>IIII', d, eoff + i * 16)
        out.append(dict(index=i, hash=h, url=urls.get(h), flags=fl >> 28, offset=off, size=size, comp=comp))
    return d, a, out

def data(a, e):
    if e['comp'] == 0xffffffff: return a[e['offset']:e['offset'] + e['size']]
    return lz4_block(a[e['offset']:e['offset'] + e['comp']], e['size'])

if __name__ == '__main__':
    d, a, ents = read(sys.argv[1]); n = 0
    for e in ents:
        if e['flags'] & 1: print('cifrado:', e['url']); continue
        name = e['url'] or '/_unnamed/%s' % e['hash'].hex()
        p = os.path.join(sys.argv[2], name.lstrip('/')); os.makedirs(os.path.dirname(p), exist_ok=True)
        open(p, 'wb').write(data(a, e)); n += 1
    print(n, 'recursos;', sum(1 for e in ents if not e['url']), 'sem nome')
