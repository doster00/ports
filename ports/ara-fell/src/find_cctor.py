"""Acha no arquivo os 2 bytes a trocar em PlatformSettings..cctor: stsfld <campo> precedido de ldc.i4.N. Uso: python -I find_cctor.py Assembly-CSharp.dll (precisa de dnfile)"""
import sys, dnfile, hashlib
p = sys.argv[1]; d = open(p, 'rb').read(); pe = dnfile.dnPE(p); t = pe.net.mdtables
tok = {}
for i, f in enumerate(t.Field.rows, 1): tok.setdefault(str(f.Name), []).append(0x04000000 | i)
td = [r for r in t.TypeDef.rows if str(r.TypeName) == 'PlatformSettings'][0]
cc = [m.row for m in td.MethodList if str(m.row.Name) == '.cctor'][0]; o = pe.get_offset_from_rva(cc.Rva)
print('sha256', hashlib.sha256(d).hexdigest(), 'cctor', hex(o))
fl = {str(f.row.Name): 0x04000000 | f.row_index for f in td.FieldList}
for n in ('GogEnabled', 'DefaultDisplayButtons', 'CanUseKeyboard'):
    k = d.find(b'\x80' + fl[n].to_bytes(4, 'little'), o); print(n, 'byte em', k - 1, 'valor', hex(d[k - 1]))
