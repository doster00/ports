#!/usr/bin/env python3
"""Regrava um asset bundle UnityFS (Unity 2019+/2020.3) sem compressão, mesmo conteúdo.

Por quê (Tails of Iron): o player Android só toca um VideoClip guardado dentro de bundle se o bundle
estiver sem compressão no disco ("AndroidVideoMedia::OpenExtractor could not translate archive:/CAB-...
to local file ... not compressed"). O vídeo da tela de carregamento do jogo novo fica em
gamescenes/loading/loadingassets e o da abertura em gamescenes/menus/bootflowassets; com eles LZ4 a tela
de carregamento espera o vídeo para sempre.

Só a biblioteca padrão (roda no Python do console). Uso: bundleunpack.py <bundle> [<saída>]
(sem saída: troca o arquivo no lugar, via .tmp). Sai 0 sem mexer se o bundle já não tem compressão.
"""
import os
import struct
import sys

CHUNK = 0x20000  # blocos de 128 KiB sem compressão


def lz4_block(src, usize):
    out = bytearray()
    i, n = 0, len(src)
    while i < n:
        tok = src[i]; i += 1
        lit = tok >> 4
        if lit == 15:
            while True:
                b = src[i]; i += 1; lit += b
                if b != 255:
                    break
        out += src[i:i + lit]; i += lit
        if i >= n:
            break
        off = src[i] | (src[i + 1] << 8); i += 2
        ml = tok & 15
        if ml == 15:
            while True:
                b = src[i]; i += 1; ml += b
                if b != 255:
                    break
        ml += 4
        start = len(out) - off
        if off >= ml:
            out += out[start:start + ml]
        else:
            for k in range(ml):
                out.append(out[start + k])
    if len(out) != usize:
        raise ValueError('lz4: %d bytes, esperados %d' % (len(out), usize))
    return bytes(out)


def decomp(kind, data, usize):
    if kind == 0:
        return data
    if kind in (2, 3):
        return lz4_block(data, usize)
    raise ValueError('compressão %d (LZMA?) não suportada' % kind)


def cstr(b, p):
    e = b.index(b'\0', p)
    return b[p:e], e + 1


def main():
    src = sys.argv[1]
    dst = sys.argv[2] if len(sys.argv) > 2 else src + '.tmp'
    d = open(src, 'rb').read()
    if not d.startswith(b'UnityFS\0'):
        sys.exit('%s: não é UnityFS' % src)
    p = 8
    ver, = struct.unpack_from('>I', d, p); p += 4
    uver, p = cstr(d, p)
    urev, p = cstr(d, p)
    size, csz, usz, flags = struct.unpack_from('>qIII', d, p); p += 20
    if ver >= 7:
        p = (p + 15) & ~15
    hdr_end = p
    if flags & 0x80:
        binfo = d[len(d) - csz:]
        data_start = hdr_end
    else:
        binfo = d[p:p + csz]
        data_start = p + csz
    if flags & 0x200:
        data_start = (data_start + 15) & ~15
    info = decomp(flags & 0x3F, binfo, usz)
    q = 16
    nblk, = struct.unpack_from('>i', info, q); q += 4
    blocks = []
    for _ in range(nblk):
        u, c, f = struct.unpack_from('>IIH', info, q); q += 10
        blocks.append((u, c, f))
    nnode, = struct.unpack_from('>i', info, q); q += 4
    nodes = []
    for _ in range(nnode):
        off, sz, nf = struct.unpack_from('>qqI', info, q); q += 20
        name, q = cstr(info, q)
        nodes.append((off, sz, nf, name))
    if (flags & 0x3F) == 0 and all((f & 0x3F) == 0 for _, _, f in blocks):
        print('%s: já sem compressão' % src)
        return 0
    raw = bytearray()
    p = data_start
    for u, c, f in blocks:
        raw += decomp(f & 0x3F, d[p:p + c], u)
        p += c
    total = sum(sz for off, sz, nf, name in nodes)
    if max(off + sz for off, sz, nf, name in nodes) > len(raw):
        sys.exit('%s: nós além dos dados (%d > %d)' % (src, total, len(raw)))
    # bloco de informações novo, sem compressão
    nb = [(min(CHUNK, len(raw) - i)) for i in range(0, len(raw), CHUNK)]
    ni = bytearray(16) + struct.pack('>i', len(nb))
    for u in nb:
        ni += struct.pack('>IIH', u, u, 0)
    ni += struct.pack('>i', len(nodes))
    for off, sz, nf, name in nodes:
        ni += struct.pack('>qqI', off, sz, nf) + name + b'\0'
    nflags = 0x40 | (flags & 0x200)          # info logo após o cabeçalho, sem compressão
    head = b'UnityFS\0' + struct.pack('>I', ver) + uver + b'\0' + urev + b'\0'
    fixed_len = len(head) + 20
    pre = fixed_len
    if ver >= 7:
        pre = (pre + 15) & ~15
    after_info = pre + len(ni)
    if nflags & 0x200:
        after_info = (after_info + 15) & ~15
    total_size = after_info + len(raw)
    out = bytearray(head + struct.pack('>qIII', total_size, len(ni), len(ni), nflags))
    out += b'\0' * (pre - len(out))
    out += ni
    out += b'\0' * (after_info - len(out))
    out += raw
    with open(dst, 'wb') as f:
        f.write(out)
    if len(sys.argv) <= 2:
        os.replace(dst, src)
    print('%s: %d blocos comprimidos -> %d sem compressão (%d -> %d bytes)' % (src, len(blocks), len(nb), len(d), len(out)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
