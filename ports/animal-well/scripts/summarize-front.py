"""Taxa por intervalo; o contador original é cumulativo e inclui a carga inicial."""
import re
import sys
from pathlib import Path

for arg in sys.argv[1:]:
    t = Path(arg).read_text(encoding='utf-8', errors='replace')
    points = [(int(n), float(s)) for n, s in re.findall(r'\[front\] (\d+) quadros mostrados em ([\d.]+) s', t)]
    print(arg)
    for (n0, s0), (n1, s1) in zip(points, points[1:]):
        if s1 > s0:
            print(f'  {s0:.1f}–{s1:.1f}s: {(n1-n0)/(s1-s0):.2f} fps ({n1-n0} quadros)')
    for line in t.splitlines():
        if '[prof] frame ' in line or '[prof] whole pass' in line:
            print(line)
