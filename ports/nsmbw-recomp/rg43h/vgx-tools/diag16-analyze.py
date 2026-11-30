import sys,json,collections,pathlib,re
d=pathlib.Path(sys.argv[1])
rows=[json.loads(s) for s in (d/'threads.jsonl').read_text().splitlines()]
t0=rows[0]['t']; rows=[r for r in rows if 55<=r['t']-t0<=75]
print('window',len(rows),'samples')
if rows:
 a,b=rows[0],rows[-1]; dt=b['t']-a['t']; prev={t['tid']:t for t in a['tasks']}
 print('temp range',min(int(r['temp']) for r in rows),max(int(r['temp']) for r in rows),'freq',collections.Counter(r['freq'] for r in rows))
 for t in b['tasks']:
  if t['tid'] in prev:
   cpu=(t['ticks']-prev[t['tid']]['ticks'])/b['hz']/dt*100
   if cpu>.2: print('thread',t['tid'],t['name'],'CPU%',round(cpu,2),'waits',collections.Counter(x['wchan'] for r in rows for x in r['tasks'] if x['tid']==t['tid']))
samples=collections.defaultdict(collections.Counter)
for s in (d/'perf-samples.txt').read_text(errors='replace').splitlines():
 m=re.match(r'\s*(\d+)\s+(\d+)\s+(.*)',s)
 if m:samples[m[1]][re.sub(r'^[0-9a-f]+\s+', '', m[3])]+=int(m[2])
total=sum(sum(v.values()) for v in samples.values())
for tid,c in sorted(samples.items(),key=lambda x:-sum(x[1].values()))[:6]:
 n=sum(c.values()); print('TID',tid,'cycle share',round(100*n/total,2))
 cats=collections.Counter()
 for sym,v in c.items():
  kind=('driver Mali' if 'libmali' in sym else 'jogo traduzido' if 'func_' in sym else 'vgx' if 'vgx::' in sym else 'audio' if 'AxDspHle' in sym else 'FIFO' if 'FIFO' in sym or 'DlWrite' in sym else 'dispatch' if 'Invoke' in sym or 'Dispatch' in sym else 'outros')
  cats[kind]+=v
 print('categories',[(k,round(100*v/n,2)) for k,v in cats.most_common()])
 for sym,v in c.most_common(12):print(round(100*v/n,2),sym)
