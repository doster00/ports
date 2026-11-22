import sys
from androguard.core.dex import DEX
import zipfile
z=zipfile.ZipFile(sys.argv[1])
want=sys.argv[2]
for n in z.namelist():
    if not n.endswith('.dex'): continue
    d=DEX(z.read(n))
    for c in d.get_classes():
        if c.get_name()==want:
            for m in c.get_methods():
                if m.get_name() in sys.argv[3:]:
                    print('###',m.get_name(),m.get_descriptor())
                    code=m.get_code()
                    if code:
                        for i in code.get_bc().get_instructions(): print('  ',i.get_name(),i.get_output())
