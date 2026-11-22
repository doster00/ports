import sys, dnfile
p = sys.argv[1]
pe = dnfile.dnPE(p)
md = pe.net.mdtables
data = open(p, 'rb').read()

def memberrefs(name):
    out = []
    for i, r in enumerate(md.MemberRef.rows, 1):
        if str(r.Name) == name:
            out.append((0x0A000000 | i, r))
    return out

for name in ('GetServerRealTime', 'FromUnixTimeSeconds', 'get_UtcDateTime', 'get_UtcNow'):
    for tok, r in memberrefs(name):
        print(name, hex(tok), r.Class.row.TypeName if hasattr(r.Class.row, 'TypeName') else '')

for i, f in enumerate(md.Field.rows, 1):
    if str(f.Name) == 'sServerTimeUTC':
        print('field sServerTimeUTC', hex(0x04000000 | i))

tok = memberrefs('GetServerRealTime')[0][0]
pat = b'\x28' + tok.to_bytes(4, 'little')
hits = [i for i in range(len(data)) if data.startswith(pat, i)]
print('call GetServerRealTime at', [hex(h) for h in hits])
for h in hits:
    print(data[h-8:h+32].hex(' '))
