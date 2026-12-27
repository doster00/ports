import UnityPy,glob,os,collections
d='slain/gamedata/game/Slain_Data/'
T={0:'DecompressOnLoad',1:'CompressedInMemory',2:'Streaming'}
tot=collections.defaultdict(lambda:[0,0.0,0]); big=[]
for f in sorted(glob.glob(d+'*.assets')+glob.glob(d+'level*')):
    if f.endswith('.resS'): continue
    env=UnityPy.load(f)
    for o in env.objects:
        if o.type.name!='AudioClip': continue
        t=o.read_typetree(); 
        pcm=t['m_Length']*t['m_Frequency']*t['m_Channels']*2/1e6
        k=(os.path.basename(f),T[t['m_LoadType']],t['m_CompressionFormat'],t['m_PreloadAudioData'],t.get('m_LoadInBackground'))
        tot[k][0]+=1; tot[k][1]+=t['m_Length']; tot[k][2]+=pcm; big.append((round(pcm,1),t['m_Name'],round(t['m_Length'],1),T[t['m_LoadType']],t['m_CompressionFormat'],t['m_PreloadAudioData'],os.path.basename(f),t['m_Resource']['m_Size']))
for k,v in tot.items(): print(k,'n',v[0],'seg %.0f'%v[1],'PCM %.0f MB'%v[2])
big.sort(reverse=True)
for b in big[:45]: print(b)
