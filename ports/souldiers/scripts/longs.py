"""longs.py <tag>...: quadros > 90 ms de cada teste, com o segundo contado da marca 'joga'"""
import re,sys
for t in sys.argv[1:]:
    d=f'D:/Projetos/ports/souldiers/captures/so-{t}/'; m={a:float(b) for a,b in re.findall(r'MARCA (\w+) frames ([\d.]+)',open(d+'inject.log').read())}
    F=[l.split() for l in open(d+'frames.txt') if l.startswith('F ')]
    print(t,[ (f"{float(f[1])-m['joga']:.1f}",int(float(f[2]))) for f in F if len(f)==4 and m['parado']<=float(f[1])<m['fim'] and float(f[2])>90])
