import csv, sys, statistics as st
rows = list(csv.DictReader(open(sys.argv[1], newline='')))
rows = [r for r in rows if r.get('draws') and r['draws'].isdigit() and r.get('sync_us') not in (None, '')]
race = [r for r in rows if int(r['draws']) > 600]
print("quadros:", len(rows), "corrida:", len(race))
f = lambda r, k: float(r[k] or 0)
cls = ["state","xconst","xprog","xff","comb","tex","vfmt","index","inline","begin","imm","surf","clear","sync","flip","other"]
print("\nPor classe de comando (media por quadro de corrida):")
print(f"  {'classe':8s} {'cabec.':>8s} {'palavras':>9s} {'ms':>7s}")
tot = 0
for c in cls:
    h = st.mean(int(r['h_'+c]) for r in race); w = st.mean(int(r['w_'+c]) for r in race); us = st.mean(f(r,'us_'+c) for r in race)/1000
    tot += us
    if us > 0.05 or h > 100: print(f"  {c:8s} {h:8.0f} {w:9.0f} {us:7.2f}")
print(f"  {'total':8s} {'':8s} {'':9s} {tot:7.2f}")
vk = ["vs","surface","stages","fs","prim","vpc","tex","hdrz","ubo","gather","tset","enc","pso","cmd"]
print("\nDentro dos desenhos (vk_on_draw), ms por quadro:")
vt = 0
for k in vk:
    us = st.mean(f(r,'vk_'+k+'_us') for r in race)/1000; vt += us
    print(f"  {k:8s} {us:6.2f}")
print(f"  total    {vt:6.2f}   draws/quadro {st.mean(int(r['draws']) for r in race):.0f}")
for k in ["texbind","cube","rttex","sampler"]:
    print(f"  x_{k}: n={st.mean(int(r['x_'+k+'_n']) for r in race):.0f} ms={st.mean(f(r,'x_'+k+'_us') for r in race)/1000:.2f}")
for k in ["array","inline","imm"]:
    print(f"  d_{k}: draws={st.mean(int(r['d_'+k]) for r in race):.0f} verts={st.mean(int(r['v_'+k]) for r in race):.0f} ms={st.mean(f(r,'d_'+k+'_us') for r in race)/1000:.2f}")
for k in ["rehash","rehash_kb","rehash_us","up","up_kb","up_us","own","own_us","syncs","sync_us"]:
    print(f"  {k}: {st.mean(f(r,k) for r in race):.1f}")
