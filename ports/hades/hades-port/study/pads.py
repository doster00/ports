import sys,zipfile
from androguard.core.dex import DEX
z=zipfile.ZipFile(sys.argv[1])
for n in z.namelist():
    if not n.endswith('.dex'): continue
    d=DEX(z.read(n))
    for c in d.get_classes():
        if c.get_name()=='Lcom/hades/port/Pads;':
            for f in c.get_fields():
                v=f.get_init_value()
                if v is not None: print('F',f.get_name(),v.get_value() if hasattr(v,'get_value') else v)
            for m in c.get_methods():
                if m.get_name() in ('pushPad','pushJoined'):
                    print('###',m.get_name())
                    code=m.get_code()
                    for i in code.get_bc().get_instructions(): print('  ',i.get_name(),i.get_output())
