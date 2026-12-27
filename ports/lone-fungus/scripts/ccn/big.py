L=open('gltrace.txt').read().splitlines(); f0=L[0].split()[0]; prog=0; mats={}; fb=0; tex=0; u4=[]; bl=''; n=0
for l in L:
    p=l.split()
    if p[0]!=f0: break
    k=p[1]
    if k=='glUseProgram': prog=int(p[2],16)
    elif k=='glBindFramebuffer': fb=int(p[3],16)
    elif k=='glBindTexture': tex=int(p[3],16)
    elif k.startswith('glBlend'): bl=k[7:]+' '+' '.join(p[2:6])
    elif k=='glUniform4f': u4=(u4+[(p[2],[round(float(x),3) for x in p[7:11]])])[-3:]
    elif k=='glUniformMatrix4fv': mats[p[2]]=[float(x) for x in p[11:27]]
    elif k.startswith('glDraw') and 'Buffer' not in k:
        n+=1
        for loc,m in mats.items():
            w=(m[0]**2+m[1]**2)**.5; h=(m[4]**2+m[5]**2)**.5
            if w>=300 or h>=250: print(n,k,'fbo',fb,'prog',prog,'tex',tex,'tam %.0fx%.0f em %.0f,%.0f'%(w,h,m[12],m[13]),bl,u4)
