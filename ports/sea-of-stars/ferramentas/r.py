import os
import sys, paramiko
c = paramiko.SSHClient()
c.set_missing_host_key_policy(paramiko.AutoAddPolicy())
c.connect(os.environ["CONSOLE_IP"], username="ark", password="ark", timeout=15, look_for_keys=False, allow_agent=False)
a = sys.argv[1] if len(sys.argv) > 1 else "-"
cmd = sys.stdin.read() if a == "-" else (open(a[1:], encoding="utf-8").read() if a.startswith("@") else a)
t = int(sys.argv[2]) if len(sys.argv) > 2 else 110
i, o, e = c.exec_command(cmd, timeout=t)
out = o.read().decode("utf-8", "replace"); err = e.read().decode("utf-8", "replace")
sys.stdout.buffer.write(out.encode("utf-8", "replace"))
if err: sys.stdout.buffer.write(("\n[stderr]\n" + err).encode("utf-8", "replace"))
print("\n[exit]", o.channel.recv_exit_status())
