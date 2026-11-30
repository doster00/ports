# Lista os componentes do GameObject 'wanings panel' (e filhos) nos dados do jogo e o MonoScript de cada um.
import UnityPy, sys, os
d = os.path.expanduser('~/gk/infinitevania/game/Infinitevania_Data')
for lv in sorted(f for f in os.listdir(d) if f.startswith('level')):
    env = UnityPy.load(os.path.join(d, lv))
    for o in env.objects:
        if o.type.name != 'GameObject': continue
        go = o.read()
        if 'wanings' not in go.m_Name.lower() and 'warning' not in go.m_Name.lower(): continue
        print(lv, 'GO', go.m_Name)
        for c in go.m_Component:
            ptr = c.component if hasattr(c, 'component') else c
            try:
                co = ptr.read()
            except Exception as e:
                print('   comp ilegível', e); continue
            tn = co.object_reader.type.name
            if tn == 'MonoBehaviour':
                try:
                    s = co.m_Script.read()
                    print('   MonoBehaviour', s.m_AssemblyName, s.m_Namespace, s.m_ClassName)
                except Exception as e:
                    print('   MonoBehaviour script AUSENTE', co.m_Script.m_FileID, co.m_Script.m_PathID, e)
            else:
                print('  ', tn)
