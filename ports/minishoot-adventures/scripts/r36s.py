"""Auxiliar SSH do R36S para o port Minishoot.
Uso:
  python r36s.py run "<comando>"            roda e imprime saída
  python r36s.py put <local> <remoto>        envia arquivo (via cat, o SFTP pode não ver /roms)
  python r36s.py get <remoto> <local>        baixa arquivo
Host em R36S_HOST (padrão IP-DO-CONSOLE); usuário/senha padrão do dArkOS (R36S_USER/R36S_PASS para mudar).
"""
import os
import sys
import time

import paramiko

HOST = os.environ.get("R36S_HOST", "IP-DO-CONSOLE")
USER = os.environ.get("R36S_USER", "ark")
PASS = os.environ.get("R36S_PASS", "ark")


def connect():
    c = paramiko.SSHClient()
    c.set_missing_host_key_policy(paramiko.AutoAddPolicy())
    c.connect(HOST, username=USER, password=PASS, timeout=10, allow_agent=False, look_for_keys=False)
    return c


def run(c, cmd, timeout=None):
    _, o, e = c.exec_command(cmd, timeout=timeout)
    out = o.read().decode("utf-8", "replace")
    err = e.read().decode("utf-8", "replace")
    return o.channel.recv_exit_status(), out, err


def put(c, local, remote):
    # SFTP não enxerga /roms; o cat precisa de pausa após o exec e blocos pequenos (senão "Socket is closed")
    ch = c.get_transport().open_session()
    ch.set_combine_stderr(True)
    ch.exec_command("cat > '%s'" % remote.replace("'", "'\\''"))
    time.sleep(0.5)
    with open(local, "rb") as f:
        while True:
            b = f.read(32768)
            if not b:
                break
            ch.sendall(b)
    ch.shutdown_write()
    return ch.recv_exit_status()


def get(c, remote, local):
    s = c.open_sftp()
    s.get(remote, local)
    s.close()


if __name__ == "__main__":
    c = connect()
    a = sys.argv[1:]
    if a[0] == "run":
        rc, out, err = run(c, a[1])
        sys.stdout.write(out)
        sys.stderr.write(err)
        sys.exit(rc)
    elif a[0] == "put":
        sys.exit(put(c, a[1], a[2]))
    elif a[0] == "get":
        get(c, a[1], a[2])
