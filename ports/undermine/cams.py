import sys, os, UnityPy
d = sys.argv[1]
files = [os.path.join(d, f) for f in os.listdir(d) if f.startswith(('level', 'sharedassets', 'globalgamemanagers', 'resources.assets')) and not f.endswith('.resS') and not f.endswith('.resource')]
env = UnityPy.load(*files)
for obj in env.objects:
    if obj.type.name != 'Camera':
        continue
    try:
        t = obj.read_typetree()
    except Exception as e:
        continue
    go = t.get('m_GameObject', {})
    name = '?'
    try:
        name = obj.assets_file.files[go['m_PathID']].read().m_Name if False else obj.read().m_GameObject.read().m_Name
    except Exception:
        pass
    tt = t.get('m_TargetTexture', {})
    print('%-40s %-28s clear=%s bg=%s depth=%s target=%s cull=%s' % (obj.assets_file.name, name, t.get('m_ClearFlags'), t.get('m_BackGroundColor'), t.get('m_Depth'), tt.get('m_PathID'), t.get('m_CullingMask', {}).get('m_Bits')))
