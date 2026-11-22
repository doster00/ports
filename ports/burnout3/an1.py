import re, sys, statistics as st
log = open(sys.argv[1], encoding='utf-8', errors='replace').read().splitlines()
rx = re.compile(r'\[PB-PERF\] flip (\d+) wall ([\d.]+) ms walk ([\d.]+) ms \(draw ([\d.]+), decode ([\d.]+)\) methods (\d+) batches (\d+) present ([\d.]+) kicks (\d+) kickwait ([\d.]+)')
rows = [tuple(float(x) for x in m.groups()) for l in log for m in [rx.search(l)] if m]
print("linhas PB-PERF:", len(rows))
print("exemplo:", [l for l in log if 'PB-PERF' in l][2000][:250])
def summ(sel, name):
    if not sel: return
    keys = ['wall','walk','draw','decode','methods','batches','present','kicks','kickwait']
    print(f"\n== {name}: {len(sel)} quadros")
    for i,k in enumerate(keys, start=1):
        v = [r[i] for r in sel]
        print(f"  {k:9s} media {st.mean(v):8.2f}  mediana {st.median(v):8.2f}  p90 {sorted(v)[int(len(v)*.9)]:8.2f}")
race = [r for r in rows if r[6] > 150]
menu = [r for r in rows if 0 < r[6] <= 150]
summ(race, "quadros com >150 lotes (corrida)")
summ(menu, "quadros com 1..150 lotes (menus/HUD)")
