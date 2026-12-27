"""Gera um lzma.tpk com a árvore do PlayerSettings (classe 129) do Unity 6000.3.26f1.

O banco de classes do UnityPy (lzma.tpk, usado pelo pmu do pmunity para arquivos sem type tree) só tem o
PlayerSettings do 6000.3 até 6000.3.0f1. No 6000.3.26f1 (Okko the Exiled, 15/12/2026) o objeto tem, em relação
ao 6000.3.0f1, medido no globalgamemanagers do jogo (1076 bytes lidos exatos):
  - 3 campos de 4 bytes depois de androidUseSwappy (valores 30, 15 e 4 bools 00 01 01 01);
  - 1 string antes de bundleVersion (o jogo tem "1.0" ali; bundleVersion = "1.1.7");
  - 1 int depois de allowedHttpConnections (valor 3).
Os nomes reais não são conhecidos: os campos novos levam nomes "pmuUnknown*". O pmu só precisa dos tamanhos
e do alinhamento para ler e regravar o objeto byte a byte.

Uso: python tpk_ps6000326.py <lzma.tpk de entrada> <saída.tpk>
Saída sem compressão (o pmu aceita TPK com compressão 0).
"""
import lzma
import struct
import sys

V = lambda maj, mi, b, t, n: (maj << 48) | (mi << 32) | (b << 16) | (t << 8) | n


class R:
    def __init__(s, b):
        s.b, s.p = b, 0

    def u(s, f):
        v = struct.unpack_from("<" + f, s.b, s.p)
        s.p += struct.calcsize(f)
        return v[0]


def varint_str(r):
    shift = ln = 0
    while True:
        c = r.b[r.p]; r.p += 1
        ln |= (c & 0x7F) << shift; shift += 7
        if not c & 0x80:
            break
    s = r.b[r.p:r.p + ln]; r.p += ln
    return s


def enc_str(s):
    out = bytearray(); n = len(s)
    while True:
        c = n & 0x7F; n >>= 7
        out.append(c | (0x80 if n else 0))
        if not n:
            break
    return bytes(out) + s


def main(src, dst):
    d = open(src, "rb").read()
    magic, ver, comp, dtype, _, _, csize, usize = struct.unpack_from("<IBBBBIII", d, 0)
    assert magic == 0x2A4B5054 and ver == 2 and dtype == 0, (hex(magic), ver, dtype)
    c = d[20:20 + csize]
    if comp == 2:  # LZMA "raw": 5 bytes de propriedades + fluxo (como o UnityPy grava)
        pr = c[0]; ds = struct.unpack_from("<I", c, 1)[0]
        flt = {"id": lzma.FILTER_LZMA1, "dict_size": ds, "lc": pr % 9, "lp": (pr // 9) % 5, "pb": pr // 45}
        blob = lzma.LZMADecompressor(format=lzma.FORMAT_RAW, filters=[flt]).decompress(c[5:], max_length=usize)
    else:
        blob = c
    if comp == 2 and len(blob) != usize:
        # UnityPy/AssetRipper gravam LZMA "raw" com cabeçalho de 5 bytes de propriedades + tamanho
        pass
    r = R(blob)
    ctime = r.u("q")
    nv = r.u("i"); versions = [r.u("Q") for _ in range(nv)]
    nc = r.u("i")
    classes = []  # (id, [(ver, cls|None)])
    for _ in range(nc):
        cid = r.u("i"); n = r.u("i"); ents = []
        for _ in range(n):
            v = r.u("Q")
            if r.u("B"):
                name, base, flags = r.u("H"), r.u("H"), r.u("B")
                er = r.u("H") if flags & 64 else None
                rr = r.u("H") if flags & 128 else None
                ents.append((v, [name, base, flags, er, rr]))
            else:
                ents.append((v, None))
        classes.append((cid, ents))
    p_common = r.p
    n = r.u("i")
    for _ in range(n):
        r.u("Q"); m = r.u("i"); r.p += 4 * m
    common_raw = blob[p_common:r.p]
    nn = r.u("i"); nodes = []
    for _ in range(nn):
        tn, nm, bs, vv, tf, mf = r.u("H"), r.u("H"), r.u("i"), r.u("h"), r.u("B"), r.u("I")
        k = r.u("H"); sub = [r.u("H") for _ in range(k)]
        nodes.append([tn, nm, bs, vv, tf, mf, sub])
    ns = r.u("i"); strings = [varint_str(r) for _ in range(ns)]
    assert r.p == len(blob), (r.p, len(blob))

    sidx = {s: i for i, s in enumerate(strings)}

    def S(s):
        b = s.encode()
        if b not in sidx:
            sidx[b] = len(strings); strings.append(b)
        return sidx[b]

    ps = dict(classes)[129]
    v3 = V(6000, 3, 0, 0, 0)
    # a árvore medida é a que vale para 6000.3.0f1 (última entrada <= 6000.3.0f1; o tpk também tem 6000.3.11f1)
    base_v, base_c = [(v, c) for v, c in ps if v <= V(6000, 3, 0, 3, 1)][-1]
    print("base PlayerSettings entry", hex(base_v), "root", base_c[4])
    root = nodes[base_c[4]]
    kids = list(root[6])
    names = [strings[nodes[k][1]].decode() for k in kids]

    def child(name):
        return kids[names.index(name)]

    def new_like(k, nm):
        n = list(nodes[k]); n[1] = S(nm); n[6] = list(n[6])
        nodes.append(n); return len(nodes) - 1

    any_int = next(k for k in kids if strings[nodes[k][0]] == b"int" and nodes[k][5] & 0x4000 == 0)
    ints = [new_like(any_int, f"pmuUnknownInt{i}") for i in range(3)]
    s_new = new_like(child("tvOSBundleVersion"), "pmuUnknownString0")
    tail = new_like(any_int, "pmuUnknownInt3")

    def ins_after(name, ks):
        i = names.index(name) + 1
        kids[i:i] = ks; names[i:i] = ["+"] * len(ks)

    ins_after("androidUseSwappy", ints)
    i = names.index("bundleVersion"); kids.insert(i, s_new); names.insert(i, "+")
    ins_after("allowedHttpConnections", [tail])
    newroot = list(root); newroot[6] = kids
    nodes.append(newroot); rid = len(nodes) - 1
    assert len(nodes) < 65536, len(nodes)

    vtyp = 0x0301  # f1
    v26 = V(6000, 3, 26, 0, 0) | vtyp  # mesmo tipo/número da entrada 6000.3.0f1 (f1)
    vnext = V(6000, 3, 27, 0, 0) | vtyp  # depois da .26 volta à árvore anterior (não medida)
    c26 = list(base_c); c26[4] = rid; c26[2] |= 128
    out_ps = []
    for v, c in ps:
        out_ps.append((v, c))
    out_ps.append((v26, c26))
    after = [c for v, c in ps if v <= vnext][-1]  # o que o tpk original daria depois da .26
    out_ps.append((vnext, after))
    out_ps.sort(key=lambda e: e[0])
    classes = [(cid, out_ps if cid == 129 else ents) for cid, ents in classes]
    if v26 not in versions:
        versions.append(v26); versions.sort()

    w = bytearray()
    w += struct.pack("<q", ctime)
    w += struct.pack("<i", len(versions)) + b"".join(struct.pack("<Q", v) for v in versions)
    w += struct.pack("<i", len(classes))
    for cid, ents in classes:
        w += struct.pack("<ii", cid, len(ents))
        for v, c in ents:
            w += struct.pack("<Q", v)
            if c is None:
                w += b"\0"
            else:
                name, base, flags, er, rr = c
                w += struct.pack("<BHHB", 1, name, base, flags)
                if flags & 64: w += struct.pack("<H", er)
                if flags & 128: w += struct.pack("<H", rr)
    w += common_raw
    w += struct.pack("<i", len(nodes))
    for tn, nm, bs, vv, tf, mf, sub in nodes:
        w += struct.pack("<HHihBIH", tn, nm, bs, vv, tf, mf, len(sub)) + b"".join(struct.pack("<H", x) for x in sub)
    w += struct.pack("<i", len(strings)) + b"".join(enc_str(s) for s in strings)
    hdr = struct.pack("<IBBBBIII", 0x2A4B5054, 2, 0, 0, 0, 0, len(w), len(w))
    open(dst, "wb").write(hdr + w)
    print("ok", dst, len(w), "bytes;", len(nodes), "nós")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
