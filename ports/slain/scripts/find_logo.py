import UnityPy,sys,os
d='slain/gamedata/game/Slain_Data'
import re
os.makedirs('tex',exist_ok=True)
qs=None
env=UnityPy.load(d)
for o in env.objects:
    t=o.type.name
    if t in('Texture2D','Sprite'):
        try: x=o.read()
        except Exception as e: continue
        n=x.m_Name
        if re.search(r'title|logo|slain|back.?from|hell',n,re.I):
            if t=='Texture2D':
                s=x.m_TextureSettings
                print(o.assets_file.name,o.path_id,t,n,x.m_Width,x.m_Height,x.m_TextureFormat,'filter',s.m_FilterMode,'aniso',s.m_Aniso,'mips',getattr(x,'m_MipCount',None),getattr(x,'m_MipMap',None))
                x.image.save(f'tex/{n}_{o.path_id}.png')
            else: print(o.assets_file.name,o.path_id,t,n,x.m_Rect.width,x.m_Rect.height,x.m_PixelsToUnits)
    if t=='QualitySettings':
        try: print('QS',{k:v for k,v in o.read_typetree().items() if k!='m_QualitySettings'}, [(q['name'],q['textureQuality'],q['antiAliasing'],q['vSyncCount'],q['anisotropicTextures']) for q in o.read_typetree()['m_QualitySettings']])
        except Exception as e: print('QS err',e)
