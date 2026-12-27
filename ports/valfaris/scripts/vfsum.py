#!/usr/bin/env python3
"""vfsum.py <tag...>: fps, p99, hitches e GPU/temperatura do trecho >= 70 s de cada teste captures/vf-<tag>."""
import re, sys, os
B = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "captures")
for tag in sys.argv[1:]:
    d = os.path.join(B, "vf-" + tag); fps = []; p99 = []; hit = 0; worst = 0
    for l in open(os.path.join(d, "log.txt"), errors="replace"):
        m = re.match(r"\[fps\] ([\d.]+) fps, frame [\d.]+ avg / ([\d.]+) p99 / ([\d.]+) worst ms, late \d+ hitch (\d+).*?total, (\d+) s", l)
        if m and int(m.group(5)) >= 70:
            fps.append(float(m.group(1))); p99.append(float(m.group(2))); hit += int(m.group(4)); worst = max(worst, float(m.group(3)))
    g = []; t = []; cl = ""
    for l in open(os.path.join(d, "mem.txt")):
        m = re.match(r"(\d+) s .* t=(\d+) gpu=(\d+) cpu=(\d+) gpuf=(\d+)", l)
        if m and int(m.group(1)) >= 70: t.append(int(m.group(2))); g.append(int(m.group(3))); cl = f"cpu {int(m.group(4))//1000} gpu {int(m.group(5))//1000000}"
    rs = re.search(r"render size (\d+x\d+)", open(os.path.join(d, "log.txt"), errors="replace").read())
    pre = "vsyncpace" if "[vsyncpace]" in open(os.path.join(d, "log.txt"), errors="replace").read() else "livre"
    av = lambda x: sum(x) / len(x) if x else 0
    print(f"{tag:5s} {rs.group(1) if rs else '?':8s} {pre:9s} {cl:17s} fps {av(fps):5.1f} (min {min(fps or [0]):4.1f}) p99 {av(p99):5.1f} ms pior {worst:6.1f} hitch {hit:3d}  GPU {av(g):3.0f}%  {min(t or [0])}-{max(t or [0])} C")
