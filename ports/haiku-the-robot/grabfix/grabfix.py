import os
#!/usr/bin/env python3
"""Haiku the Robot: tira dos shaders convertidos (GLES3) as inversões verticais do Direct3D na leitura da cópia
da tela (GrabPass), que no OpenGL ES mostram a parte de cima espelhada embaixo.

Uso: grabfix.py <entrada.assets> <saida.assets>

- Custom/Scanlines (fragmento): `u_xlat0.z = (-u_xlat0.y) + 1.0;` (o `#if UNITY_UV_STARTS_AT_TOP uv.y = 1 - uv.y`
  do shader) -> `u_xlat0.z = u_xlat0.y;`
- Blendmodes/Subtract (vértice): ComputeGrabScreenPos do Direct3D `u_xlat0.xwy * vec3(0.5, 0.5, -0.5)`
  -> `vec3(0.5, 0.5, 0.5)` (o do OpenGL)
Só nos subprogramas GLES3 (plataforma 9) que leem a cópia da tela; o resto do arquivo não muda.
"""
import sys
import UnityPy
sys.path.insert(0, os.path.expanduser('~/gk/portmaster-unity/convert'))
from pmunity.shaders.blob import ShaderBlobs

FIX = {
    'Custom/Scanlines': (b'_GrabTexture', b'u_xlat0.z = (-u_xlat0.y) + 1.0;', b'u_xlat0.z = u_xlat0.y;'),
    'Blendmodes/Subtract': (b'_BackgroundTexture', b'u_xlat0.xwy * vec3(0.5, 0.5, -0.5);', b'u_xlat0.xwy * vec3(0.5, 0.5, 0.5);'),
}
src, dst = sys.argv[1], sys.argv[2]
env = UnityPy.load(src)
changed = 0
for obj in env.objects:
    if obj.type.name != 'Shader':
        continue
    t = obj.read_typetree()
    name = t['m_ParsedForm']['m_Name']
    if name not in FIX:
        continue
    tex, old, new = FIX[name]
    sb = ShaderBlobs(t)
    if 9 not in sb.platforms:
        continue
    ents = sb.entries(9)
    n = 0
    for e in ents:
        if e is not None and tex in e.code and old in e.code:
            e.code = e.code.replace(old, new)
            n += 1
    print('%s: %d subprograma(s) corrigido(s)' % (name, n))
    if n:
        sb.set_entries(9, ents, sb.segments(9) if sb.nested else None)
        sb.store()
        obj.save_typetree(t)
        changed += n
if not changed:
    sys.exit('nada a corrigir em ' + src)
open(dst, 'wb').write(env.file.save())
print('gravado', dst)
