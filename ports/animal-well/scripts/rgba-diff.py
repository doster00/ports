# Compara duas capturas RGBA cruas (kmsgrab) do mesmo tamanho: média por canal de cada uma e diferença absoluta média / % de pixels que diferem > limiar.
# Uso: rgba-diff.py <a.rgba> <b.rgba> [largura=1024] [altura=768] [limiar=24]
import sys
a, b = open(sys.argv[1], 'rb').read(), open(sys.argv[2], 'rb').read()
w = int(sys.argv[3]) if len(sys.argv) > 3 else 1024; h = int(sys.argv[4]) if len(sys.argv) > 4 else 768; lim = int(sys.argv[5]) if len(sys.argv) > 5 else 24
n = w * h; sa = [0, 0, 0]; sb = [0, 0, 0]; sd = [0, 0, 0]; big = 0
for i in range(0, n * 4, 4):
    m = 0
    for c in range(3):
        x, y = a[i + c], b[i + c]; sa[c] += x; sb[c] += y; d = abs(x - y); sd[c] += d; m = max(m, d)
    big += m > lim
print('média A  R %.1f G %.1f B %.1f' % tuple(v / n for v in sa))
print('média B  R %.1f G %.1f B %.1f' % tuple(v / n for v in sb))
print('|A-B|    R %.2f G %.2f B %.2f   pixels com diferença > %d: %.2f%%' % (*(v / n for v in sd), lim, 100 * big / n))
