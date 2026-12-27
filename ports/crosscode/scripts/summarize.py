"""Summarize [cc-measure] lines: python summarize.py <results folder>"""
import json, pathlib, re, sys
for log in sorted(pathlib.Path(sys.argv[1]).glob("*/log.txt")):
    text = log.read_text(encoding="utf-8", errors="replace")
    print("==", log.parent.name, re.findall(r"phase .* reached ms=\d+|title reached ms=\d+", text), "game errors:", text.count("game error"))
    for line in re.findall(r"\[cc-measure\] (\{.*\})", text):
        d = json.loads(line); s = d["state"]
        where = "loading" if s["loading"] else s["map"] or ("title" if s["title"] else "-")
        print(f'  t={d["t"]:6} {where:16} fps={d["fps"]:5} js avg={d["jsMs"]["avg"]:7} p50={d["jsMs"]["p50"]:7} p95={d["jsMs"]["p95"]:7} present={d["presentMs"]["p50"]:6} rss={d["rssMb"]} anon={d["anonMb"]} heap={d["heapMb"]}/{d["heapTotalMb"]} canvas={d["nativeCanvas"]["liveBytes"]/1e6:.0f}MB')
    if "calls" in d:
        print("  canvas ms/frame", d["canvasMsPerFrame"]); [print("   ", c) for c in d["calls"][:7] + d["modes"]]
    system = log.parent / "system.log"
    if system.exists():
        rows = system.read_text().splitlines()
        for name in ("MemAvailable", "SwapFree", "swapped", "temp", "cpu"):
            v = [int(x) for x in re.findall(name + r"[:=]+(\d+)", "\n".join(rows))]
            if v: print(f"  {name}: min={min(v)} max={max(v)} last={v[-1]}")
