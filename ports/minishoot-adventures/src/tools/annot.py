"""Anota desmontagem (llvm-objdump) do main IL2CPP com nomes do script.json do Il2CppDumper.
Uso: python annot.py <script.json> <dis.txt> ; campos: 'bl alvo' e 'ldrb/ldr ... #off' mantidos."""
import json, re, sys, bisect, pickle, os
sj, dis = sys.argv[1], sys.argv[2]
cache = sj + '.pkl'
if os.path.exists(cache): addrs, names = pickle.load(open(cache, 'rb'))
else:
    j = json.load(open(sj, encoding='utf-8'))
    m = sorted((x['Address'], x['Name']) for x in j['ScriptMethod'])
    addrs = [a for a, _ in m]; names = [n for _, n in m]
    pickle.dump((addrs, names), open(cache, 'wb'))
def name(a):
    i = bisect.bisect_right(addrs, a) - 1
    if i < 0: return '?'
    return names[i] + ('' if addrs[i] == a else '+%#x' % (a - addrs[i]))
for l in open(dis, encoding='utf-8', errors='replace'):
    l = l.rstrip()
    m = re.search(r'\b(bl|b)\s+0x([0-9a-f]+)', l)
    if m and m.group(1) == 'bl': l += '    ; ' + name(int(m.group(2), 16))
    print(l)
