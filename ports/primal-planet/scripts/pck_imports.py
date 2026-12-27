"""Conta .import do pck por tipo de caminho (path= / path.<feature>=)."""
import collections, re, sys, struct
sys.argv=[sys.argv[0], sys.argv[1], 'list']
exec(open(__file__.replace('pck_imports.py','pck.py')).read().split("f,ent=load")[0])
f, ent = load(sys.argv[1]); c = collections.Counter(); ex = {}
for k,(o,s) in ent.items():
    if not k.endswith('.import'): continue
    f.seek(o); d = f.read(s).decode()
    keys = tuple(sorted(set(re.findall(r'^(path(?:\.\w+)?)=', d, re.M))))
    c[keys] += 1; ex.setdefault(keys, k)
for k,v in c.items(): print(v, k, ex[k])
