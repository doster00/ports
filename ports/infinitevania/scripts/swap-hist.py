# swap-hist.py prof-N.txt : histograma dos intervalos entre swaps (linhas "swap <µs> ..." do UA_PROF do pmunity)
# Espalhado entre 20 e 36 ms com CPU/GPU sobrando = cadência (ver port-knowledge/entries/unity-cadencia-30fps-kmsdrm.md).
import collections
import sys

ts = []
for line in open(sys.argv[1]):
    if line.startswith('swap '):
        ts += [int(x) for x in line.split()[1:]]
d = [(b - a) / 1000 for a, b in zip(ts, ts[1:])]
if not d:
    sys.exit('nenhuma linha swap')
h = collections.Counter(int(x // 4) * 4 for x in d)
print(len(d), 'intervalos; média %.1f ms' % (sum(d) / len(d)))
for k in sorted(h):
    print('%3d-%3d ms %4d %s' % (k, k + 4, h[k], '#' * (h[k] // 4)))
print('seq:', ' '.join('%.0f' % x for x in d[:60]))
