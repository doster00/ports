import sys, dnfile
p = sys.argv[1]
pe = dnfile.dnPE(p)
md = pe.net.mdtables
data = open(p, 'rb').read()

def method_owner():
    owner = {}
    types = md.TypeDef.rows
    for ti, t in enumerate(types):
        for m in t.MethodList:
            owner[m.row_index] = str(t.TypeName)
    return owner
owner = method_owner()
init_tok = None
for i, r in enumerate(md.MemberRef.rows, 1):
    if str(r.Name) == 'get_Initialized':
        print('memberref get_Initialized', hex(0x0A000000 | i), getattr(r.Class.row, 'TypeName', '?'))
        if str(getattr(r.Class.row, 'TypeName', '')) == 'SteamManager': init_tok = 0x0A000000 | i
print('SteamManager.get_Initialized', hex(init_tok))
for i, m in enumerate(md.MethodDef.rows, 1):
    if str(m.Name) == 'OnGUI' and owner.get(i) == 'TitleEncounter':
        rva = m.Rva
        off = pe.get_offset_from_rva(rva)
        h = data[off]
        if h & 3 == 2:
            size, code = h >> 2, off + 1
        else:
            size = int.from_bytes(data[off+4:off+8], 'little'); code = off + 12
        print('TitleEncounter.OnGUI rva', hex(rva), 'code', hex(code), 'size', size)
        body = data[code:code+size]
        print(body[:40].hex(' '))
        pat = b'\x28' + init_tok.to_bytes(4, 'little')
        print('call get_Initialized at', [hex(code + i) for i in range(size) if body.startswith(pat, i)])
