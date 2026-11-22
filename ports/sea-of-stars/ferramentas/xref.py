import sys, re
# uso: xref.py arquivo.s 0xADDR [0xADDR...]  -> enderecos de instrucao que montam ADDR com adrp+add
targets = [int(a, 16) for a in sys.argv[2:]]
want = {(t & ~0xfff, t & 0xfff): t for t in targets}
pages = {}  # reg -> page
rx_adrp = re.compile(r'^\s*([0-9a-f]+):\s+adrp\s+(x\d+), ([0-9a-f]+)')
rx_add = re.compile(r'^\s*([0-9a-f]+):\s+add\s+(x\d+), (x\d+), #0x([0-9a-f]+)')
rx_fn = re.compile(r'^([0-9a-f]+) <(.*)>:')
fn = ''
with open(sys.argv[1], errors='replace') as f:
    for line in f:
        m = rx_fn.match(line)
        if m: fn = m.group(1); pages.clear(); continue
        m = rx_adrp.match(line)
        if m: pages[m.group(2)] = int(m.group(3), 16); continue
        m = rx_add.match(line)
        if m and m.group(3) in pages:
            k = (pages[m.group(3)], int(m.group(4), 16))
            if k in want: print('%x %s fn=%s' % (want[k], m.group(1), fn))
