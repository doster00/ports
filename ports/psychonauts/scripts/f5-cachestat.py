import json,sys,glob,os
d=json.load(open(sys.argv[1]))
for k,v in d.items():
    if isinstance(v,(dict,list)): print(k,"len",len(v))
    else: print(k,v)
print("failures sample:",d.get("failures",[])[:2])
