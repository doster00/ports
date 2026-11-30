# inspect-camera.py LEVEL_FILE: componentes e dados das câmeras "Game Camera*" de uma cena
import sys, UnityPy
env = UnityPy.load(sys.argv[1])
af = None
objs = {}
for o in env.objects:
    objs[o.path_id] = o
for o in env.objects:
    if o.type.name != 'GameObject': continue
    g = o.read_typetree()
    if not g['m_Name'].startswith(('Game Camera', 'Minimap', 'MapCamera')): continue
    print('==', g['m_Name'], 'active', g['m_IsActive'], 'layer', g['m_Layer'])
    for comp in g['m_Component']:
        pid = comp['component']['m_PathID']
        co = objs.get(pid)
        if co is None: print('   (externo)', pid); continue
        if co.type.name == 'MonoBehaviour':
            try:
                mb = co.read(check_read=False)
                name = mb.m_Script.read().m_ClassName
                en = mb.m_Enabled
            except Exception as e:
                name, en = 'erro ' + str(e)[:60], '?'
            print('   MB', name, 'enabled', en)
            continue
        t = co.read_typetree()
        if co.type.name == 'MonoBehaviour':
            s = t['m_Script']
            name = '?'
            try:
                name = co.assets_file.objects[s['m_PathID']].read_typetree()['m_ClassName'] if s['m_FileID'] == 0 else env.files and next((x.read_typetree()['m_ClassName'] for x in [] ), '?')
            except Exception: pass
            try:
                name = co.read().m_Script.read().m_ClassName
            except Exception: pass
            keys = {k: v for k, v in t.items() if k not in ('m_GameObject', 'm_Script', 'm_ObjectHideFlags', 'm_CorrespondingSourceObject', 'm_PrefabInstance', 'm_PrefabAsset', 'm_EditorHideFlags', 'm_EditorClassIdentifier', 'm_Name')}
            print('   MB', name, 'enabled', t.get('m_Enabled'), {k: v for k, v in list(keys.items())[:14]})
        elif co.type.name == 'Camera':
            print('   Camera', {k: t[k] for k in ('m_Enabled', 'm_ClearFlags', 'm_BackGroundColor', 'm_Depth', 'orthographic', 'orthographic size', 'm_TargetTexture', 'm_NormalizedViewPortRect') if k in t}, 'mask', hex(t['m_CullingMask']['m_Bits']))
        elif co.type.name == 'Transform':
            print('   Transform pos', t['m_LocalPosition'], 'parent', t['m_Father']['m_PathID'])
        else:
            print('  ', co.type.name)
