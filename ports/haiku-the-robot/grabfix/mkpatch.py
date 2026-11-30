#!/usr/bin/env python3
"""Gera grabfix.json: o conserto dos shaders de cópia da tela (ver grabfix.py) como bytes trocados no lugar,
sem mudar o tamanho de nenhum objeto, para o gancho post_convert aplicar no aparelho (python3 puro).

Uso: mkpatch.py <pasta com sharedassets0/1.assets convertidos pelo setup> <saida.json>

Para cada shader: só o segmento GLES3 alterado é recomprimido (LZ4) e gravado no MESMO lugar do
compressedBlob, completado com zeros até o tamanho antigo; os outros segmentos e plataformas ficam com os
bytes originais. Assim o arquivo tem o mesmo tamanho e só mudam alguns bytes dentro de cada Shader.
"""
import sys, os, json, hashlib, base64
import lz4.block, UnityPy
sys.path.insert(0, os.path.expanduser('~/gk/portmaster-unity/convert'))
from pmunity.shaders.blob import ShaderBlobs, parse_blob, build_blob, build_segments, blob_segments

FIX = {
    'sharedassets0.assets': ('Custom/Scanlines', b'_GrabTexture', b'u_xlat0.z = (-u_xlat0.y) + 1.0;', b'u_xlat0.z = u_xlat0.y;'),
    'sharedassets1.assets': ('Blendmodes/Subtract', b'_BackgroundTexture', b'u_xlat0.xwy * vec3(0.5, 0.5, -0.5);', b'u_xlat0.xwy * vec3(0.5, 0.5, 0.5);'),
}
PLAT = 9
src_dir, out_json = sys.argv[1], sys.argv[2]
patch = {}
for fname, (shader, tex, old, new) in FIX.items():
    path = os.path.join(src_dir, fname)
    orig = open(path, 'rb').read()
    env = UnityPy.load(path)
    done = False
    for obj in env.objects:
        if obj.type.name != 'Shader':
            continue
        t = obj.read_typetree()
        if t['m_ParsedForm']['m_Name'] != shader:
            continue
        raw = bytearray(t['compressedBlob'])
        pi = list(t['platforms']).index(PLAT)
        offs, clens, dlens = t['offsets'][pi], t['compressedLengths'][pi], t['decompressedLengths'][pi]
        nested = isinstance(offs, list)
        if not nested:
            offs, clens, dlens = [offs], [clens], [dlens]
        sb = ShaderBlobs(t)
        old_segs = sb.platforms[PLAT] if nested else [sb.platforms[PLAT]]
        ents = sb.entries(PLAT)
        n = 0
        for e in ents:
            if e is not None and getattr(e, 'code', None) and tex in e.code and old in e.code:
                e.code = e.code.replace(old, new)
                n += 1
        if not n:
            continue
        sb.set_entries(PLAT, ents, sb.segments(PLAT) if nested else None)
        new_segs = sb.platforms[PLAT] if nested else [sb.platforms[PLAT]]
        assert len(new_segs) == len(old_segs)
        for si, (o, c, d) in enumerate(zip(offs, clens, dlens)):
            nseg = new_segs[si]
            if nseg == old_segs[si]:
                continue
            z = lz4.block.compress(nseg, mode='high_compression', store_size=False)
            if len(z) > c:
                sys.exit('%s: o bloco novo (%d) não cabe no lugar do antigo (%d)' % (shader, len(z), c))
            raw[o:o + c] = z + b'\0' * (c - len(z))
            clens[si], dlens[si] = len(z), len(nseg)
            print('%s: segmento %d, %d subprograma(s); LZ4 %d -> %d bytes, texto %d -> %d' % (shader, si, n, c, len(z), d, len(nseg)))
            done = True
        if not nested:
            clens, dlens = clens[0], dlens[0]
        t['compressedBlob'] = bytes(raw)
        t['compressedLengths'][pi] = clens
        t['decompressedLengths'][pi] = dlens
        obj.save_typetree(t)
    if not done:
        sys.exit('%s: nada a corrigir' % fname)
    fixed = env.file.save()
    if len(fixed) != len(orig):
        sys.exit('%s: o tamanho mudou (%d -> %d)' % (fname, len(orig), len(fixed)))
    # trechos diferentes (juntando os que estão a menos de 16 bytes)
    ranges, i, n = [], 0, len(orig)
    while i < n:
        if orig[i] != fixed[i]:
            j = i
            while j < n and (orig[j] != fixed[j] or any(orig[k] != fixed[k] for k in range(j, min(j + 16, n)))):
                j += 1
            ranges.append((i, j))
            i = j
        else:
            i += 1
    print('%s: %d trecho(s), %d bytes trocados' % (fname, len(ranges), sum(b - a for a, b in ranges)))
    patch[fname] = {
        'shader': shader,
        'size': n,
        'md5_before': hashlib.md5(orig).hexdigest(),
        'md5_after': hashlib.md5(fixed).hexdigest(),
        'ranges': [[a, base64.b64encode(orig[a:b]).decode(), base64.b64encode(fixed[a:b]).decode()] for a, b in ranges],
    }
json.dump(patch, open(out_json, 'w'), indent=1)
print('gravado', out_json)
