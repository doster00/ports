#!/usr/bin/env python3
"""First launch: find the user's Xbox disc image in gamedata/ and copy the game's files to gamedata/assets. By doster00.

usage: setup.py <port folder>       exit code 0: gamedata/assets is ready
Reads the disc's own file system (XDVDFS); needs only python3. The image is only read, never changed.
"""
import glob
import hashlib
import os
import struct
import sys
import time

MAGIC = b"MICROSOFT*XBOX*MEDIA"
STARTS = (0, 0x18300000, 0x0FD90000, 0x02080000)              # game partition only, full Xbox disc, other dumps
XBE_SHA1 = "82ecf164bfb1919d44e116d078c96f484972eb1b"         # the USA disc this port was translated from

TEXT = {
    "pt": ("Preparando o jogo (só na primeira vez)", "Copiando os arquivos do disco: %d%%", "Não desligue o console.", "A: sair",
           "Ponha a imagem do seu disco de Xbox (USA, .iso) em ports/hp1ss/gamedata e abra de novo.",
           "Este disco não serve: o port foi feito para a versão USA de Xbox.", "Falta espaço no cartão: são necessários %d MB livres.",
           "A cópia falhou: %s", "Pronto. A imagem .iso já pode ser apagada do cartão."),
    "en": ("Preparing the game (first launch only)", "Copying the disc's files: %d%%", "Do not turn the console off.", "A: leave",
           "Put your own Xbox disc image (USA, .iso) in ports/hp1ss/gamedata and launch again.",
           "This disc does not work: the port was made for the USA Xbox version.", "Not enough space on the card: %d MB free are needed.",
           "The copy failed: %s", "Done. The .iso can now be deleted from the card."),
}


class Disc:
    def __init__(self, path):
        self.f = open(path, "rb"); self.start = None
        for s in STARTS:
            self.f.seek(s + 0x10000); head = self.f.read(28)
            if head[:20] == MAGIC: self.start = s; self.root = struct.unpack("<II", head[20:28]); return

    def files(self):
        """(name, sector, size) of every file."""
        out = []; todo = [("", self.root)]
        while todo:
            base, (sector, size) = todo.pop()
            if not size: continue
            self.f.seek(self.start + sector * 2048); d = self.f.read(size); seen = set(); nodes = [0]
            while nodes:
                n = nodes.pop()
                if n in seen or n + 14 > len(d): continue
                seen.add(n); left, right, sec, length, attr, k = struct.unpack_from("<HHIIBB", d, n)
                if left == 0xFFFF: continue
                name = d[n + 14:n + 14 + k].decode("latin-1")
                if not name or "/" in name or "\\" in name or name in (".", ".."): raise ValueError("bad directory")
                (todo if attr & 0x10 else out).append((base + name + "/", (sec, length)) if attr & 0x10 else (base + name, sec, length))
                nodes += [x * 4 for x in (left, right) if x]
        return sorted(out, key=lambda x: x[1])

    def read(self, sector, size):
        self.f.seek(self.start + sector * 2048); return self.f.read(size)


class View:
    """Progress and messages with the menu's own drawing; plain text when there is no screen."""
    def __init__(self, port):
        self.s = None; self.last = 0
        try:
            sys.path.insert(0, os.path.join(port, "menu")); import portmenu; self.s = portmenu.Screen("#8c1f28")
        except Exception as e: print("setup: no screen:", e)
        try: lang = open(os.path.join(port, "menu.cfg")).read().strip()       # the language chosen in the menu
        except OSError: lang = "pt"
        self.t = TEXT.get(lang, TEXT["pt"])

    def show(self, lines, part=None, force=False):
        if not force and time.time() - self.last < 0.2: return
        self.last = time.time()
        if not self.s:
            if force: print("setup:", " ".join(lines))
            return
        s = self.s; s.keys(); k = s.k; mx = int(28 * k); w = s.w - 2 * mx; s.begin(); s.box(0, 0, s.w, 5 * k, s.accent)
        s.text(mx, 24 * k, "Harry Potter 1", s.FG, "t"); y = 24 * k + s.height("t") + 30 * k
        for ln in lines:
            for x in s.wrap(ln, w): s.text(mx, y, x, s.FG); y += s.height() * 1.25
            y += 8 * k
        if part is not None: s.box(mx, y + 8 * k, w, 18 * k, s.PANEL); s.box(mx, y + 8 * k, w * part, 18 * k, s.accent)
        s.end()

    def stop(self, line):
        print("setup:", line); t0 = time.time()
        while self.s and time.time() - t0 < 60:
            self.show([line, self.t[3]], force=True)
            if set(self.s.keys()) & {"a", "b", "quit"}: break
            time.sleep(0.05)
        return 1


def main(port):
    data = os.path.join(port, "gamedata"); out = os.path.join(data, "assets"); v = View(port); t = v.t; os.makedirs(data, exist_ok=True)
    def good(folder):
        try: return hashlib.sha1(open(os.path.join(folder, "default.xbe"), "rb").read()).hexdigest() == XBE_SHA1
        except OSError: return False
    found = False
    for path in sorted(glob.glob(os.path.join(glob.escape(data), "*.[iI][sS][oO]"))):
        d = Disc(path)
        if d.start is None: print("setup: not an Xbox disc:", os.path.basename(path)); continue
        found = True; files = d.files(); xbe = [f for f in files if f[0].lower() == "default.xbe"]
        if not xbe or hashlib.sha1(d.read(*xbe[0][1:])).hexdigest() != XBE_SHA1: print("setup: other version:", os.path.basename(path)); continue
        total = sum(f[2] for f in files); have = 0; todo = []
        for name, sector, size in files:                       # an interrupted copy goes on where it stopped
            p = os.path.join(out, *name.split("/"))
            if os.path.isfile(p) and os.path.getsize(p) == size: have += size
            else: todo.append((p, sector, size))
        st = os.statvfs(data); need = total - have + (64 << 20)
        if st.f_bavail * st.f_frsize < need: return v.stop(t[6] % (need >> 20))
        try:
            for p, sector, size in todo:
                os.makedirs(os.path.dirname(p), exist_ok=True); d.f.seek(d.start + sector * 2048)
                with open(p + ".part", "wb") as o:
                    while size:
                        b = d.f.read(min(size, 4 << 20))
                        if not b: raise OSError("the .iso is incomplete")
                        o.write(b); size -= len(b); have += len(b); v.show([t[0], t[1] % (100 * have // total), t[2]], have / total)
                os.replace(p + ".part", p)
            os.sync()
        except OSError as e: return v.stop(t[7] % e)
        open(os.path.join(out, ".ok"), "w").close(); print("setup: %d files, %d MB" % (len(files), total >> 20))
        for _ in range(60): v.show([t[8]], 1.0, True); time.sleep(0.05)
        return 0
    if good(out): open(os.path.join(out, ".ok"), "w").close(); return 0      # files already copied by hand
    return v.stop(t[5] if found else t[4])


if __name__ == "__main__":
    code = 1
    try: code = main(os.path.abspath(sys.argv[1]))
    except Exception:
        import traceback; traceback.print_exc()
    sys.stdout.flush(); sys.stderr.flush(); os._exit(code)
