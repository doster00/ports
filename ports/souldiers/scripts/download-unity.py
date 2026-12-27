"""Baixa os instaladores oficiais do Unity 2019.4.32f1 em faixas (lição de bo-teal-lotus: GET inteiro pode vir vazio)."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from urllib.request import Request, urlopen
import os, time
BASE = "https://download.unity3d.com/download_unity/f88bf0bee961/"
FILES = ("TargetSupportInstaller/UnitySetup-Android-Support-for-Editor-2019.4.32f1.exe",
         "Windows64EditorInstaller/UnitySetup64-2019.4.32f1.exe")
OUT = Path(__file__).resolve().parents[1] / "donors" / "installers"
CHUNK = 16 << 20

def part(url, a, b):
    for t in range(4):
        try:
            with urlopen(Request(url, headers={"Range": f"bytes={a}-{b}"}), timeout=60) as r:
                total = r.headers.get("Content-Range", "")
                d = r.read()
            if not total.startswith(f"bytes {a}-{b}/") or len(d) != b - a + 1:
                raise OSError("faixa invalida: " + total)
            return d
        except OSError:
            if t == 3: raise
            time.sleep(t + 1)

def size(url):
    with urlopen(Request(url, headers={"Range": "bytes=0-0"}), timeout=60) as r:
        return int(r.headers["Content-Range"].split("/")[1])

for f in FILES:
    n, dst = size(BASE + f), OUT / Path(f).name
    if dst.is_file() and dst.stat().st_size == n:
        print("ja existe", dst.name); continue
    tmp = dst.with_suffix(".part")
    starts = list(range(0, n, CHUNK))
    with tmp.open("wb") as o, ThreadPoolExecutor(6) as p:
        for i in range(0, len(starts), 6):
            for d in [x for x in p.map(lambda a: part(BASE + f, a, min(a + CHUNK, n) - 1), starts[i:i+6])]:
                o.write(d)
    os.replace(tmp, dst); print("ok", dst.name, n, flush=True)
