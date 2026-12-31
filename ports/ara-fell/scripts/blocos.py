# a captura e' feita de blocos 2x2 iguais? (pixel art desenhada a 2x) uso: blocos.py <png...>
import sys
from PIL import Image, ImageChops
for f in sys.argv[1:]:
    a=Image.open(f).convert('RGB'); best=None
    for oy in (0,1):
        for ox in (0,1):
            c=a.crop((ox,oy,ox+(a.width-ox)//2*2,oy+(a.height-oy)//2*2)); w,h=c.width//2,c.height//2
            # 4 subimagens por nearest: diferenca maxima contra a 1a
            s=[c.transform((w,h),Image.AFFINE,(2,0,dx,0,2,dy),Image.NEAREST) for dy in (0,1) for dx in (0,1)]
            m=Image.new('RGB',(w,h))
            for x in s[1:]: m=ImageChops.lighter(m,ImageChops.difference(s[0],x))
            g=[max(p) for p in m.getdata()]; r=(100*sum(v>8 for v in g)/len(g),100*sum(v>0 for v in g)/len(g),max(g),ox,oy)
            if best is None or r<best: best=r
    print(f[-26:],a.size,'>8: %.2f%%  >0: %.2f%%  max %d  fase %d,%d'%best)
