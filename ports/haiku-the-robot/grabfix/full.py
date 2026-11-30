import os
import sys, UnityPy
sys.path.insert(0, os.path.expanduser('~/gk/portmaster-unity/convert'))
from pmunity.shaders.blob import ShaderBlobs
want = sys.argv[1]
for f in sys.argv[2:]:
    env = UnityPy.load(f)
    for obj in env.objects:
        if obj.type.name != 'Shader':
            continue
        t = obj.read_typetree()
        if t['m_ParsedForm']['m_Name'] != want:
            continue
        sb = ShaderBlobs(t)
        for e in sb.entries(9):
            if b'Grab' in e.code or b'Background' in e.code:
                print(e.keywords, e.local_keywords)
                print(e.code.decode('latin1'))
