import os
import sys, paramiko
c = paramiko.SSHClient(); c.set_missing_host_key_policy(paramiko.AutoAddPolicy())
c.connect(os.environ["CONSOLE_IP"], username="ark", password="ark", look_for_keys=False, allow_agent=False)
s = c.open_sftp()
op = sys.argv[1]
if op == "get": s.get(sys.argv[2], sys.argv[3])
else: s.put(sys.argv[2], sys.argv[3])
print("ok")
