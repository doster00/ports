import os
# Mostra, nos shaders com GrabPass já convertidos (GLES), as linhas que leem a cópia da tela.
import sys, re, UnityPy
sys.path.insert(0, os.path.expanduser('~/gk/portmaster-unity/convert'))
from pmunity.shaders.blob import ShaderBlobs
NAMES = {'Particles/Standard Unlit', 'Particles/Standard Surface', 'Blendmodes/Subtract', 'Custom/Scanlines'}
for f in sys.argv[1:]:
    env = UnityPy.load(f)
    for obj in env.objects:
        if obj.type.name != 'Shader':
            continue
        t = obj.read_typetree()
        name = t['m_ParsedForm']['m_Name']
        if name not in NAMES:
            continue
        sb = ShaderBlobs(t)
        print('==', name, 'plataformas', list(sb.platforms))
        for plat in sb.platforms:
            ents = sb.entries(plat)
            hits = [e for e in ents if b'_GrabTexture' in e.code or b'_BackgroundTexture' in e.code]
            print('  plat', plat, len(ents), 'subprogramas,', len(hits), 'com grab')
            if hits:
                code = hits[0].code.decode('latin1')
                for ln in code.split('\n'):
                    if re.search(r'Grab|Background|ProjectionParams|gl_Position|TEXCOORD', ln):
                        print('    ', ln.strip()[:160])
                break
