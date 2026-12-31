#!/bin/bash
# WSL: desempacota data.unity3d e resume texturas/áudio/shaders/câmeras
cat > /tmp/af_i.py <<'P'
import UnityPy,sys,collections
env=UnityPy.load(sys.argv[1]); c=collections.Counter(); fmt=collections.defaultdict(lambda:[0,0]); big=[]; aud=collections.defaultdict(lambda:[0,0])
for o in env.objects:
    n=o.type.name; c[n]+=1
    if n=='Texture2D':
        d=o.read(); f=str(d.m_TextureFormat); s=d.m_CompleteImageSize; fmt[f][0]+=1; fmt[f][1]+=s; big.append((s,d.m_Name,d.m_Width,d.m_Height,f,d.m_IsReadable))
    elif n=='Shader':
        try: d=o.read(); print('shader', d.m_ParsedForm.m_Name)
        except Exception as e: print('shader err',e)
    elif n=='AudioClip':
        d=o.read(); k=(d.m_LoadType,d.m_CompressionFormat,d.m_PreloadAudioData); aud[k][0]+=1; aud[k][1]+=d.m_Resource.m_Size
    elif n=='Camera':
        t=o.read_typetree(); print('cam',t['orthographic'],t.get('orthographic size'),t['m_Depth'],t['m_HDR'],t['m_AllowMSAA'],t['m_NormalizedViewPortRect'])
print(c); print({k:(v[0],v[1]>>20) for k,v in fmt.items()}); print({k:(v[0],v[1]>>20) for k,v in aud.items()})
for b in sorted(big,reverse=True)[:30]: print(b)
P
~/gk/venv/bin/python -I /tmp/af_i.py ~/gk/arafell/game/"Ara Fell_Data"/data.unity3d
