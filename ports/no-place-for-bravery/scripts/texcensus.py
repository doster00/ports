#!/usr/bin/env python3
"""Censo das Texture2D do No Place for Bravery (Switch). Uso: texcensus.py <romfs/Data> <saida.tsv>
Lê só metadados (sem decodificar). Saída: arquivo, path_id, nome, w, h, formato, mips, bytes, stream (resS), plataforma."""
import sys, os, collections, UnityPy

data, out = sys.argv[1], sys.argv[2]
files = sorted(f for f in os.listdir(data) if f.endswith('.assets') or f in ('globalgamemanagers', 'resources.assets') or f.startswith('level'))
tot = collections.Counter(); cnt = collections.Counter(); rows = []
for f in files:
    try:
        env = UnityPy.load(os.path.join(data, f))
    except Exception as e:
        print('falhou', f, e); continue
    for o in env.objects:
        if o.type.name != 'Texture2D': continue
        try:
            t = o.read()
        except Exception as e:
            print('ler', f, o.path_id, e); continue
        sd = getattr(t, 'm_StreamData', None)
        size = sd.size if sd and sd.size else len(t.image_data or b'')
        fmt = t.m_TextureFormat.name if hasattr(t.m_TextureFormat, 'name') else str(t.m_TextureFormat)
        blob = getattr(t, 'm_PlatformBlob', b'') or b''
        rows.append((f, o.path_id, t.m_Name, t.m_Width, t.m_Height, fmt, t.m_MipCount, size, sd.path if sd else '', len(blob)))
        tot[fmt] += size; cnt[fmt] += 1
with open(out, 'w', encoding='utf-8') as fo:
    fo.write('arquivo\tpath_id\tnome\tw\th\tformato\tmips\tbytes\tstream\tblob\n')
    for r in rows: fo.write('\t'.join(map(str, r)) + '\n')
print('texturas', len(rows), 'MB', sum(tot.values()) >> 20)
for k, v in tot.most_common(): print(f'{k:20s} {cnt[k]:6d} {v >> 20:6d} MB')
big = sorted(rows, key=lambda r: -r[7])[:25]
for r in big: print(r[0], r[2][:40], f'{r[3]}x{r[4]}', r[5], 'mips', r[6], r[7] >> 20, 'MB', 'blob', r[9])
