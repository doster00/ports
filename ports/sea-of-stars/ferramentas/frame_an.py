"""Analisa o rastreio de quadro ([sos/frame]) do launch.log: usos por imagem e stores candidatos a DONT_CARE."""
import re, sys
from collections import defaultdict, OrderedDict

lines = open(sys.argv[1], encoding="utf-8", errors="replace").read().splitlines()
frames, cur = [], None
for l in lines:
    if "==== quadro rastreado" in l:
        cur = []; frames.append(cur)
    elif "==== fim do quadro" in l:
        cur = None
    elif cur is not None and "[sos/frame] p" in l:
        cur.append(l)
    elif cur is not None and "[sos/frame] fim:" in l and cur:
        m = re.search(r"fim: (\d+) draws (\d+) dispatch", l)
        cur[-1] = cur[-1] + f" ||draws={m.group(1)} disp={m.group(2)}"
print(f"quadros rastreados: {len(frames)}")
if not frames:
    sys.exit()
fr = frames[-1]
att_re = re.compile(r"i(\d+|\?)\((\d+)x(\d+) f(\d+) u0x([0-9a-f]+)\)(\w+)/(\w+)(?:\+st(\w+)/(\w+))?")
FMT = {37: "RGBA8", 43: "RGBA8srgb", 44: "BGRA8", 50: "BGRA8srgb", 64: "A2B10G10R10", 97: "RGBA16F", 122: "B10G11R11",
       124: "D16", 126: "D32", 129: "D24S8", 130: "D32S8", 76: "R16F", 83: "RG16F", 100: "R32F", 9: "R8", 16: "RG8"}
uses = OrderedDict()
info = {}
tot_draws = 0
print("\n--- sequencia do ultimo quadro ---")
for idx, l in enumerate(fr):
    m = re.search(r"p(\d+) (\d+)x(\d+) r(\d+) sub=(\d+) clears=(\d+)", l)
    dm = re.search(r"draws=(\d+) disp=(\d+)", l)
    d = dm.group(1) if dm else "?"
    tot_draws += int(dm.group(1)) if dm else 0
    atts = att_re.findall(l)
    desc = []
    for a in atts:
        iid, w, h, f, u, lo, st, slo, sst = a
        f = int(f); u = int(u, 16)
        info[iid] = (w, h, f, u)
        uses.setdefault(iid, []).append((idx, lo, st, slo, sst))
        desc.append(f"i{iid}:{FMT.get(f, f)} {lo}/{st}" + (f" st {slo}/{sst}" if slo else ""))
    print(f"{idx:3d} {m.group(2)}x{m.group(3)} r{m.group(4)} sub={m.group(5)} draws={d}  " + " | ".join(desc))
print(f"total de draws (aprox.): {tot_draws}")

print("\n--- candidatos: store que ninguem le depois ---")
cands = []
for iid, us in uses.items():
    w, h, f, u = info[iid]
    sampled = u & 0x4; xsrc = u & 0x1; inp = u & 0x80; storage = u & 0x8; transient = u & 0x40
    for k, (idx, lo, st, slo, sst) in enumerate(us):
        later = us[k + 1:]
        for which, op, nxt in (("cor/prof", st, [x[1] for x in later]), ("estencil", sst, [x[3] for x in later])):
            if op != "ST":
                continue
            if which == "estencil" and not slo:
                continue
            next_load = nxt[0] == "LOAD" if nxt else None
            if next_load:
                continue
            reason = "ultimo uso no quadro" if not nxt else f"proximo uso {nxt[0]}"
            flags = []
            if sampled: flags.append("SAMPLED (pode ser amostrada depois: conferir)")
            if xsrc: flags.append("TRANSFER_SRC")
            if inp: flags.append("INPUT_ATT")
            seguro = not (sampled or xsrc or inp)
            bytes_ = int(w) * int(h) * (8 if f in (97, 130) else 4 if f not in (124,) else 2)
            cands.append((seguro, idx, iid, which, w, h, FMT.get(f, f), reason, flags, bytes_))
for c in sorted(cands, key=lambda c: (not c[0], c[1])):
    seguro, idx, iid, which, w, h, f, reason, flags, b = c
    print(f"{'SEGURO ' if seguro else 'verif. '} p{idx} i{iid} {which} {w}x{h} {f} ~{b/1024:.0f} KB: {reason}; {', '.join(flags) or 'sem leitura possivel'}")

print("\n--- imagens com STORAGE (perdem AFBC no Mali) ---")
for iid, (w, h, f, u) in info.items():
    if u & 0x8:
        print(f"i{iid} {w}x{h} {FMT.get(f, f)} usage=0x{u:x}")
print("\n--- imagens por formato (anexos do quadro) ---")
byf = defaultdict(list)
for iid, (w, h, f, u) in info.items():
    byf[FMT.get(f, f)].append(f"i{iid}:{w}x{h}:u0x{u:x}")
for f, l in byf.items():
    print(f, len(l), " ".join(l[:12]))
