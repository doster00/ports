#!/usr/bin/env python3
"""Slain: efeitos sonoros Vorbis/DecompressOnLoad -> IMA ADPCM/CompressedInMemory (mesmo FSB5 do FMOD).
Passo 1: audio_adpcm.py dec  Slain_Data pasta     (gera pcm e lista.txt; depois: ./ima lista.txt)
Passo 2: audio_adpcm.py mux  Slain_Data pasta     (gera pasta/resources.assets e pasta/anexo.bin, a juntar no fim de resources.resource)
Passo 3: audio_adpcm.py test Slain_Data pasta     (decodifica pelo FMOD e compara com o original)"""
import sys,struct,os,io,wave,math,array,UnityPy
from UnityPy.export.AudioClipConverter import extract_audioclip_samples as ex
import fmod_toolkit
cmd,D,W=sys.argv[1:4]; src=os.path.join(D,'resources.assets'); RES=os.path.getsize(os.path.join(D,'resources.resource'))
def clips():
    for o in UnityPy.load(src).objects:
        if o.type.name=='AudioClip':
            t=o.read_typetree()
            if t['m_LoadType']==0: yield o,t
def pcm(b):
    w=wave.open(io.BytesIO(b)); return w.getnchannels(),w.getframerate(),w.readframes(w.getnframes())
os.makedirs(W,exist_ok=True)
if cmd=='dec':
    L=[]
    for o,t in clips():
        if t['m_Length']>60: continue
        ch,fr,d=pcm(list(ex(o.read(),False).values())[0]); assert ch==t['m_Channels'],t
        open(f'{W}/{o.path_id}.pcm','wb').write(d); L.append(f'{o.path_id}.pcm {ch} {o.path_id}.ima')
    open(f'{W}/lista.txt','w',newline='\n').write('\n'.join(L)+'\n'); print(len(L),'clipes')
FQ={8000:1,11000:2,11025:3,16000:4,22050:5,24000:6,32000:7,44100:8,48000:9}
def fsb(ch,fr,frames,data):
    h=0|FQ[fr]<<1|(ch-1)<<5|0<<6|frames<<34; data+=b'\0'*(-len(data)%32); sh=struct.pack('<Q',h)+b'\0'*28
    return b'FSB5'+struct.pack('<6I',1,1,len(sh),0,len(data),7)+b'\0'*32+sh+data
if cmd=='mux':
    A=bytearray(open(src,'rb').read()); out=bytearray(b'\0'*(-RES%32)); n=0
    for o,t in clips():
        p=o.byte_start; L=struct.unpack_from('<i',A,p)[0]; q=p+4+((L+3)&~3)
        if t['m_Length']>60: struct.pack_into('<i',A,q,2); continue
        frames=os.path.getsize(f'{W}/{o.path_id}.pcm')//2//t['m_Channels']; b=fsb(t['m_Channels'],t['m_Frequency'],frames,open(f'{W}/{o.path_id}.ima','rb').read())
        struct.pack_into('<i',A,q,1); r=t['m_Resource']; old=struct.pack('<QQi',r['m_Offset'],r['m_Size'],1)
        k=A.index(old,q,o.byte_start+o.byte_size); struct.pack_into('<QQi',A,k,RES+len(out),len(b),2); out+=b; n+=1
    open(f'{W}/resources.assets','wb').write(A); open(f'{W}/anexo.bin','wb').write(out); print(n,'clipes',len(out)/1e6,'MB')
if cmd=='test':
    A=open(f'{W}/anexo.bin','rb').read(); bad=[]; sn=[]
    N={o.path_id:o.read_typetree() for o in UnityPy.load(f'{W}/resources.assets').objects if o.type.name=='AudioClip'}
    for i,(o,t) in enumerate(clips()):
        if t['m_Length']>60 or i%8: continue
        r=N[o.path_id]['m_Resource']; b=A[r['m_Offset']-RES:][:r['m_Size']]
        c=o.read(); ch,fr,d=pcm(list(fmod_toolkit.raw_to_wav(b,t['m_Name'],t['m_Channels'],t['m_Frequency']).values())[0])
        x=array.array('h',open(f'{W}/{o.path_id}.pcm','rb').read()); y=array.array('h',d[:len(d)//2*2]); m=min(len(x),len(y),200000)
        e=sum((x[j]-y[j])**2 for j in range(m)); s=sum(x[j]**2 for j in range(m)); snr=10*math.log10((s+1)/(e+1)); sn.append(snr)
        if snr<12 or abs(len(x)-len(y))>128: bad.append((t['m_Name'],round(snr,1),len(x),len(y)))
    print('testados',len(sn),'SNR min %.1f media %.1f dB'%(min(sn),sum(sn)/len(sn)),bad[:12])
