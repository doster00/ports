"""uso (WSL): python3 addr2sym.py <offset hex> ... -> função da .so do jogo que contém cada offset"""
import bisect, os, subprocess, sys
SO = os.path.expanduser('~/rush-rally-origins-work/gamedata/lib/arm64-v8a/libRushRallyRemastered.so')
out = subprocess.run(['aarch64-linux-gnu-nm', '-D', '-C', '--defined-only', SO], capture_output=True, text=True).stdout
syms = []
for l in out.splitlines():
    p = l.split(' ', 2)
    if len(p) == 3 and p[1] in 'tTwW':
        syms.append((int(p[0], 16), p[2]))
syms.sort()
keys = [s[0] for s in syms]
for a in sys.argv[1:]:
    v = int(a, 16)
    i = bisect.bisect_right(keys, v) - 1
    print('0x%x = %s +0x%x' % (v, syms[i][1], v - syms[i][0]))
