# Lista os shaders do jogo com GrabPass (m_ParsedForm: passe m_Type 2) e onde estão.
import sys, glob, os, UnityPy
d = sys.argv[1]
files = sorted(glob.glob(os.path.join(d, '*.assets')) + glob.glob(os.path.join(d, 'level*')) + [os.path.join(d, 'globalgamemanagers')])
seen = {}
for f in files:
    try:
        env = UnityPy.load(f)
    except Exception as e:
        continue
    for obj in env.objects:
        if obj.type.name != 'Shader':
            continue
        try:
            t = obj.read_typetree()
        except Exception:
            continue
        pf = t.get('m_ParsedForm') or {}
        name = pf.get('m_Name', '?')
        grabs = []
        for si, ss in enumerate(pf.get('m_SubShaders', [])):
            for pi, p in enumerate(ss.get('m_Passes', [])):
                if p.get('m_Type') == 2:
                    grabs.append((si, pi, p.get('m_TextureName', '')))
        if grabs and name not in seen:
            seen[name] = (os.path.basename(f), grabs)
for n, (f, g) in sorted(seen.items()):
    print('%-50s %-24s %s' % (n, f, g))
print(len(seen), 'shaders com GrabPass')
