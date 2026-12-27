"""Envia o port para o R36S num fluxo tar (um canal SSH). Dados do jogo vão só para o cartão do próprio usuário.
Uso: python stage.py [bin] [nvn] [romfs] [spv] [scripts]   (sem argumentos: tudo)
Destino: /roms/ports/minishootadventure/{bin/ms-nvn, nvn/patched, romfs, spv, r36s-boot.sh}"""
import os, sys, tarfile, time, hashlib
sys.path.insert(0, os.path.dirname(__file__))
import r36s

P = os.path.normpath(os.path.join(os.path.dirname(__file__), ".."))
D = "/roms/ports/minishootadventure"
ITEMS = {
    "bin": [(os.path.join(P, "build/bin/ms-nvn"), "bin/ms-nvn")],
    "nvn": [(os.path.join(P, "build/nvn/patched"), "nvn/patched")],
    "romfs": [(os.path.join(P, "gamedata/v393216/RomFS"), "romfs")],
    "spv": [(os.path.join(P, "build/nvn/spv"), "spv")],
    "scripts": [(os.path.join(P, "scripts/r36s-boot.sh"), "r36s-boot.sh")],
}
want = sys.argv[1:] or list(ITEMS)

class W:
    def __init__(s, ch): s.ch = ch; s.n = 0
    def write(s, b):
        s.ch.sendall(b); s.n += len(b); return len(b)

c = r36s.connect()
for k in want:
    for src, dst in ITEMS[k]:
        r36s.run(c, "mkdir -p %s && rm -rf %s/%s" % (D, D, dst))
        ch = c.get_transport().open_session(); ch.set_combine_stderr(True)
        ch.exec_command("tar -x -C %s -f -" % D); time.sleep(0.5)
        w = W(ch); t0 = time.time()
        with tarfile.open(fileobj=w, mode="w|", bufsize=1 << 16) as tf:
            tf.add(src, arcname=dst)
        ch.shutdown_write(); rc = ch.recv_exit_status(); out = ch.makefile().read().decode(errors="replace")
        print("%s: %.1f MB em %.0f s rc=%d %s" % (dst, w.n / 1e6, time.time() - t0, rc, out.strip()[:300]))
h = hashlib.sha256(open(os.path.join(P, "build/bin/ms-nvn"), "rb").read()).hexdigest()
print("local ms-nvn", h[:16]); print(r36s.run(c, "sha256sum %s/bin/ms-nvn; du -sh %s/*" % (D, D))[1])
