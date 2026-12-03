# xref.py: acha ADRP+ADD (e ADRP+LDR) em main.text.seg que apontam para endereços dados. Uso: python3 xref.py guestdir addr...
import sys, struct
g = sys.argv[1]; targets = {int(a, 16) for a in sys.argv[2:]}
TEXT = 0x8005000
code = open(g + '/main.text.seg', 'rb').read()
n = len(code) // 4
words = struct.unpack('<%dI' % n, code[:n*4])
pages = {t & ~0xfff: t for t in targets}
for i, w in enumerate(words):
    if (w & 0x9f000000) != 0x90000000: continue
    rd = w & 31
    imm = ((w >> 5) & 0x7ffff) << 2 | ((w >> 29) & 3)
    if imm & (1 << 20): imm -= 1 << 21
    pc = TEXT + i*4
    page = (pc & ~0xfff) + (imm << 12)
    if page not in {t & ~0xfff for t in targets}: continue
    for j in range(i+1, min(i+8, n)):
        w2 = words[j]
        if (w2 & 0xffc00000) == 0x91000000 and ((w2 >> 5) & 31) == rd:
            a = page + ((w2 >> 10) & 0xfff)
            if a in targets: print('%x -> %x (text+0x%x)' % (pc, a, pc - TEXT))
            break
