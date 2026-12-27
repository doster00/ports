import json,struct,sys
d=json.load(open(sys.argv[1],encoding='utf-8-sig'))
print({k:(v if not isinstance(v,list) else len(v)) for k,v in d.items()})
for di in d['directories'][:3]:
    print('DIR',repr(di['path']),{k:v for k,v in di.items() if k not in('entries',)}.keys(), len(di['entries']))
    for r in di['entries'][:4]:
        raw=bytes.fromhex(r['data']); attr=struct.unpack_from('<I',raw)[0]
        print('  ',{k:(v if k!='data' else v[:80]+'...') for k,v in r.items()}, hex(attr), raw[304:318])
print([di['path'] for di in d['directories']])
