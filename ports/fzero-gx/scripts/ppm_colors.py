import sys, collections
d = open(sys.argv[1], 'rb').read()
parts = d.split(b'\n', 3); w, h = map(int, parts[1].split()); px = parts[3]
c = collections.Counter(px[i:i+3] for i in range(0, w*h*3, 3*7))
for k, n in c.most_common(8): print(tuple(k), n)
