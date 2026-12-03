# Compara dois despejos DM_VK_DUMP do mesmo quadro: os alvos (não texturas) de mesmo nome de passe/alvo, e o último 1280x720 de cada.
import os, sys, re
a, b = sys.argv[1], sys.argv[2]
def tgts(d): return sorted(f for f in os.listdir(d) if '_t_' not in f and f.endswith('.raw'))
def diff(pa, pb):
    x, y = open(pa, 'rb').read(), open(pb, 'rb').read()
    if len(x) != len(y): return None
    n = len(x); s = sum(abs(x[i] - y[i]) for i in range(0, n, 7)) / (n / 7)
    big = sum(1 for i in range(0, n, 7) if abs(x[i] - y[i]) > 24) / (n / 7) * 100
    return s, big
ta, tb = tgts(a), tgts(b)
print(len(ta), len(tb), 'alvos;', 'ex.:', ta[:2])
fa = [f for f in ta if '1280x720' in f][-1]; fb = [f for f in tb if '1280x720' in f][-1]
print('final:', fa, fb, 'diff média %.2f, %.1f%% bytes > 24' % diff(os.path.join(a, fa), os.path.join(b, fb)))
key = lambda f: re.sub(r'_p\d+_', '_', f)
mb = {key(f): f for f in tb}; first = None
for f in ta:
    g = mb.get(key(f))
    if g and first is None:
        r = diff(os.path.join(a, f), os.path.join(b, g))
        if r and r[1] > 1: first = (f, g, r)
print('primeiro alvo divergente (por nome sem o nº do passe):', first)
