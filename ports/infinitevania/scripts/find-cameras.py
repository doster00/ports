# find-cameras.py GAME_DATA: câmeras de cada cena (nome, profundidade, cullingMask, alvo, pós-processamento URP)
import sys, os, glob, UnityPy
d = sys.argv[1]
files = sorted(glob.glob(os.path.join(d, 'level*')), key=lambda p: (len(p), p))
for f in files:
    if f.endswith('.resS'): continue
    env = UnityPy.load(f)
    cams = []
    for obj in env.objects:
        if obj.type.name != 'Camera': continue
        c = obj.read_typetree()
        go = obj.assets_file.files.get(c['m_GameObject']['m_PathID']) if hasattr(obj.assets_file, 'files') else None
        gname = '?'
        try:
            gname = env.assets[0] and obj.assets_file.objects[c['m_GameObject']['m_PathID']].read_typetree()['m_Name']
        except Exception as e:
            pass
        cams.append((gname, c.get('m_Enabled'), c.get('m_Depth'), c.get('m_CullingMask', {}).get('m_Bits'), c.get('m_TargetTexture', {}).get('m_PathID'), c['m_GameObject']['m_PathID']))
    # dados URP das câmeras
    extra = {}
    for obj in env.objects:
        if obj.type.name != 'MonoBehaviour': continue
        try:
            t = obj.read_typetree()
        except Exception:
            continue
        if 'm_RenderPostProcessing' in t or 'm_CameraType' in t and 'm_Cameras' in t:
            extra[t['m_GameObject']['m_PathID']] = {k: t.get(k) for k in ('m_RenderPostProcessing', 'm_CameraType', 'm_Cameras', 'm_RendererIndex', 'm_Antialiasing', 'm_RenderShadows')}
    if cams:
        print('==', os.path.basename(f))
        for g, en, dep, mask, tt, gid in cams:
            print(f'   {g!r} enabled={en} depth={dep} mask={mask:#x} target={tt} urp={extra.get(gid)}')
