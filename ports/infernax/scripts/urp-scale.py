# urp-scale.py <original data.unity3d> <saida> <escala>
# Troca m_RenderScale (float no offset 132 do UniversalRenderPipelineAsset path_id 3014), como no experimento 0,75.
import sys, struct, UnityPy
src, dst, scale = sys.argv[1], sys.argv[2], float(sys.argv[3])
env = UnityPy.load(src)
done = 0
for obj in env.objects:
    if obj.path_id == 3014:
        raw = bytearray(obj.get_raw_data())
        old = struct.unpack_from('<f', raw, 132)[0]
        assert abs(old - 1.0) < 1e-6, f'valor inesperado {old}'
        struct.pack_into('<f', raw, 132, scale)
        obj.set_raw_data(bytes(raw)); done += 1
        print('path_id 3014: m_RenderScale', old, '->', scale)
assert done == 1
open(dst, 'wb').write(env.file.save(packer='lz4'))
