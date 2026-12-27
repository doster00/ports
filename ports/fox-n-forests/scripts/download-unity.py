"""Baixa os instaladores oficiais da Unity 5.6.4p2 por faixas e confere o MD5 do .ini oficial."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from urllib.request import Request, urlopen
from http.client import HTTPException
import configparser, hashlib, os, sys, time
BASE = "https://download.unity3d.com/download_unity/278fc6850ee0/"
OUT = Path(__file__).resolve().parents[1] / "donors" / "installers"
CHUNK = 4 * 1024 * 1024

def get(url, rng=None):
    for attempt in range(8):
        try:
            with urlopen(Request(url, headers={"Range": f"bytes={rng[0]}-{rng[1]}"} if rng else {}), timeout=40) as r:
                data = r.read()
                if rng and (not r.headers.get("Content-Range", "").startswith(f"bytes {rng[0]}-") or len(data) != rng[1] - rng[0] + 1):
                    raise OSError("faixa incompleta")
                return data, r.headers
        except (OSError, HTTPException):
            if attempt == 7: raise
            time.sleep(attempt + 1)

ini = configparser.ConfigParser(interpolation=None, strict=False)
ini.read_string(get(BASE + "unity-5.6.4p2-win.ini")[0].decode("utf-8-sig"))
print("secoes:", ini.sections(), flush=True)
OUT.mkdir(parents=True, exist_ok=True)
for sec in ("Android", "Unity"):
    url = BASE + ini[sec]["url"]; dst = OUT / Path(ini[sec]["url"]).name; md5 = ini[sec]["md5"]
    if not (dst.is_file() and hashlib.md5(dst.read_bytes()).hexdigest() == md5):
        total = int(get(url, (0, 0))[1]["Content-Range"].split("/")[1])
        h = hashlib.md5(); tmp = dst.with_suffix(".part")
        with tmp.open("wb") as f, ThreadPoolExecutor(4) as pool:
            for d, _ in pool.map(lambda s: get(url, (s, min(s + CHUNK, total) - 1)), range(0, total, CHUNK)):
                f.write(d); h.update(d)
        if h.hexdigest() != md5: sys.exit(f"MD5 diferente em {dst.name}")
        os.replace(tmp, dst)
    print("ok", dst.name, dst.stat().st_size, md5, flush=True)
