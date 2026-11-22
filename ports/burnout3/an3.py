import csv, sys, statistics as st
rows = [r for r in csv.DictReader(open(sys.argv[1], newline='')) if r.get('sync_us') not in (None,'') and r['draws'].isdigit()]
race = [r for r in rows if int(r['draws']) > 600]
f = lambda r,k: float(r[k] or 0)
vk = ["tex","cmd","gather","ubo","stages","tset","surface","prim","enc","fs","vs","pso","vpc","hdrz"]
print("vk_on_draw, escalado por draws/draws_timed (ms/quadro):")
tot=0
for k in vk:
    v = st.mean(f(r,'vk_'+k+'_us')*int(r['draws'])/max(1,int(r['draws_timed'])) for r in race)/1000; tot+=v
    print(f"  {k:8s} {v:6.2f}")
print(f"  soma     {tot:6.2f}  (medido inteiro: arrays+imm+inline = {st.mean(f(r,'d_array_us')+f(r,'d_imm_us')+f(r,'d_inline_us') for r in race)/1000:.2f})")
cls = ["state","xconst","xprog","xff","comb","tex","vfmt","index","inline","begin","imm","surf","clear","sync","flip","other"]
print("\ncomandos, escalado por cabecalhos/cronometrados (ms/quadro):")
tot=0
for c in cls:
    v = st.mean(f(r,'us_'+c)*int(r['h_'+c])/max(1,int(r['ht_'+c])) for r in race)/1000; tot+=v
    if v>0.1: print(f"  {c:8s} {v:6.2f}")
print(f"  soma     {tot:6.2f}  (inclui os desenhos dentro de 'begin')")
