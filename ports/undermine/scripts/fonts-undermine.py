from pathlib import Path
import UnityPy
folder = Path('/mnt/d/Projetos/ports/undermine/game/UnderMine/UnderMine_Data')
for filename in ('resources.assets','sharedassets0.assets','sharedassets1.assets','globalgamemanagers.assets'):
    env = UnityPy.load(str(folder / filename))
    for obj in env.objects:
        if obj.type.name == 'Font':
            font = obj.read()
            out = ['Font',font.m_Name]
            try:
                out.append(font.m_Texture.read().m_Name)
            except Exception:
                pass
            print(filename,*out)
        elif obj.type.name == 'Texture2D':
            name = obj.peek_name()
            if name and any(token in name.lower() for token in ('font','glyph','tmpro','sdf','textmesh','typeface','dejavu','liberation','arial')):
                print(filename,'Texture',name)
