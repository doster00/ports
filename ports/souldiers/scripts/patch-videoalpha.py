"""WSL: Hidden/VideoDecodeAndroid (shader do pmunity) com alfa 1 no passe RGBAExternal_To_RGBA.

Problema (23/12/2026): o vídeo de abertura sai branco. O passe escreve SV_Target0.w = _AlphaParam, mas o
_AlphaParam não é propriedade declarada do shader e, no modo RenderTexture do VideoPlayer, o Unity Android
não parece defini-lo -> uniforme 0 -> o RT fica transparente e a RawImage mostra o fundo branco do splash.
Correção: troca de mesmo tamanho no GLSL dentro do blob LZ4 ("_AlphaParam;" -> "1.0;        "), recomprime.

uso: patch-videoalpha.py <apk de entrada> <apk de saída>
"""
import sys, io, zipfile, os
import lz4.block
import UnityPy

SRC, OUT = sys.argv[1:3]
ENTRY = "assets/bin/Data/Resources/unity_builtin_extra"
OLD = b"SV_Target0.w = _AlphaParam;"
NEW = b"SV_Target0.w = 1.0;        "
assert len(OLD) == len(NEW)

z = zipfile.ZipFile(SRC)
env = UnityPy.load(io.BytesIO(z.read(ENTRY)))
done = 0
for o in env.objects:
    if o.type.name != "Shader":
        continue
    t = o.read_typetree()
    if t["m_ParsedForm"]["m_Name"] != "Hidden/VideoDecodeAndroid":
        continue
    blob = bytes(t["compressedBlob"])
    offs, clens, dlens = t["offsets"], t["compressedLengths"], t["decompressedLengths"]
    print("offsets", offs, "clens", clens, "dlens", dlens)
    # 2019.4: listas simples (uma entrada por plataforma); versões novas usam listas de listas
    flat = lambda v: v if not v or not isinstance(v[0], list) else [x for s in v for x in s]
    fo, fc, fd = flat(offs), flat(clens), flat(dlens)
    newblob = bytearray()
    newo, newc = [], []
    for off, cl, dl in zip(fo, fc, fd):
        raw = lz4.block.decompress(blob[off:off + cl], uncompressed_size=dl)
        n = raw.count(OLD)
        print("segmento", off, cl, dl, "ocorrências", n)
        raw = raw.replace(OLD, NEW)
        done += n
        comp = lz4.block.compress(raw, store_size=False)
        newo.append(len(newblob)); newc.append(len(comp)); newblob += comp
    assert done >= 1, "texto do alfa não encontrado"
    if offs and isinstance(offs[0], list):
        t["offsets"], t["compressedLengths"] = [newo], [newc]
    else:
        t["offsets"], t["compressedLengths"] = newo, newc
    t["compressedBlob"] = list(newblob)
    o.save_typetree(t)
print("trocas", done)
newdata = env.file.save()

# APK: mesma ordem, compressão e alinhamento (como scripts/swap-dll.py)
raw = open(SRC, "rb")
with zipfile.ZipFile(OUT, "w") as out:
    for i in z.infolist():
        raw.seek(i.header_offset + 26); b = raw.read(4)
        old = i.header_offset + 30 + int.from_bytes(b[:2], "little") + int.from_bytes(b[2:], "little")
        d = newdata if i.filename == ENTRY else z.read(i)
        e = zipfile.ZipInfo(i.filename, i.date_time); e.compress_type = i.compress_type; e.external_attr = i.external_attr
        if i.compress_type == 0:
            al = 4096 if old % 4096 == 0 else 4; at = out.fp.tell() + 30 + len(i.filename.encode()); pad = -at % al
            if pad and pad < 4: pad += al
            e.extra = (b"\x35\xd9" + (pad - 4).to_bytes(2, "little") + bytes(pad - 4)) if pad else b""
        out.writestr(e, d)
t2 = zipfile.ZipFile(OUT)
assert t2.testzip() is None and t2.namelist() == z.namelist()
print("ok", OUT, os.path.getsize(OUT))
