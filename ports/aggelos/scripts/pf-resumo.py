import re, sys, glob, os
rows = []
for f in sorted(sys.argv[1:]):
    t = open(f, encoding='utf-8', errors='replace').read()
    rh = re.search(r'rh=0x(\w+)', t); objs = re.search(r'objs=(\d+)', t)
    fps = [float(x) for x in re.findall(r'XX_FPS measured=([\d.]+)', t)][-8:]
    w = re.findall(r'AGG_WAITS sleep=(\d+)/(\d+)us', t)[-3:]
    cyc = re.search(r'([\d,]+)\s+cycles', t); ins = re.search(r'([\d,]+)\s+instructions', t); r17 = re.search(r'([\d,]+)\s+r17', t)
    n = lambda m: int(m.group(1).replace(',', '')) if m else 0
    f_ = sum(fps) / len(fps) if fps else 0
    sl = sum(int(a) * int(b) for a, b in w) / len(w) / 1000 if w else 0  # ms de sono por 2 s
    work = (2000 - sl) / (f_ * 2) if f_ else 0
    c, i, r = n(cyc) / 6, n(ins) / 6, n(r17) / 6
    stop = bool(re.search(r'^STOP ', t, re.M))
    rows.append((os.path.basename(f), rh.group(1)[:6] if rh else '?', objs.group(1) if objs else '?', f_, min(fps or [0]), work,
                 c / f_ / 1e6 if f_ else 0, i / c if c else 0, r / f_ / 1e3 if f_ else 0, stop))
print(f"{'arquivo':16} {'rh':6} {'objs':5} {'fps':>5} {'min':>5} {'ms/q':>5} {'Mcic/q':>6} {'IPC':>5} {'r17k/q':>6}")
for r in rows:
    print(f"{r[0]:16} {r[1]:6} {r[2]:5} {r[3]:5.1f} {r[4]:5.1f} {r[5]:5.1f} {r[6]:6.1f} {r[7]:5.2f} {r[8]:6.0f}{'  STOP' if r[9] else ''}")
