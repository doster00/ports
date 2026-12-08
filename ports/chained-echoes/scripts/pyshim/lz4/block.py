# lz4.block mínimo (só decompress), para ferramentas do DroidPlay sem o pacote lz4.
class LZ4BlockError(Exception): pass
def decompress(src, uncompressed_size=-1):
    src = memoryview(bytes(src)); n = len(src); i = 0; out = bytearray()
    while i < n:
        tok = src[i]; i += 1; lit = tok >> 4
        if lit == 15:
            while True:
                b = src[i]; i += 1; lit += b
                if b != 255: break
        out += src[i:i+lit]; i += lit
        if i >= n: break
        off = src[i] | (src[i+1] << 8); i += 2
        if off == 0 or off > len(out): raise LZ4BlockError('offset inválido')
        ml = tok & 15
        if ml == 15:
            while True:
                b = src[i]; i += 1; ml += b
                if b != 255: break
        ml += 4; s = len(out) - off
        if ml <= off: out += out[s:s+ml]
        else:
            for k in range(ml): out.append(out[s+k])
    if uncompressed_size >= 0 and len(out) != uncompressed_size: raise LZ4BlockError(f'tamanho {len(out)} != {uncompressed_size}')
    return bytes(out)
