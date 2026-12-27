import UnityPy,re
d='slain/gamedata/game/Slain_Data/'
for f in ['resources.assets','globalgamemanagers.assets','sharedassets0.assets','sharedassets1.assets','Resources/unity_builtin_extra']:
    env=UnityPy.load(d+f)
    for o in env.objects:
        if o.type.name=='Shader':
            t=o.read_typetree(); s=t.get('m_Script',''); 
            if isinstance(s,bytes): s=s.decode('latin1')
            nm=t.get('m_Name') or (re.search(r'Shader "([^"]+)"',s) or [0,'?'])[1]
            pf=(t.get('m_ParsedForm') or {}).get('m_Name'); 
            print(f,o.path_id,pf or nm,'plat',t.get('platforms'), len(s), sorted(set(re.findall(r'SubProgram "(\w+)',s))))
env=UnityPy.load(d+'globalgamemanagers')
for o in env.objects:
    if o.type.name in('GraphicsSettings','PlayerSettings','QualitySettings'):
        try:
            t=o.read_typetree(); print(o.type.name, str(t)[:3500] if o.type.name=='QualitySettings' else {k:v for k,v in t.items() if re.search('API|graphics|aspect|Screen|Resol|company|product|targetDev|MTRend|gles',k,re.I)})
        except Exception as e: print(o.type.name,e)
