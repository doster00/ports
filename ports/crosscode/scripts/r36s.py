"""SSH helper for the R36S (known_hosts is enforced: an unknown or changed host key stops it).

  python r36s.py run "<command>"
  python r36s.py tree <local folder> <remote folder>     streams a tar, so it also works on /roms
  python r36s.py get <remote folder> <local folder>      fetches a small result folder

R36S_HOST / R36S_USER / R36S_PASS override dArkOS defaults.
In Git Bash, prefix with MSYS_NO_PATHCONV=1 or /roms becomes a Windows path.
"""
import io
import os
import pathlib
import shlex
import sys
import tarfile

import paramiko


def connect():
    client = paramiko.SSHClient()
    client.load_system_host_keys()
    client.set_missing_host_key_policy(paramiko.RejectPolicy())
    client.connect(os.environ.get("R36S_HOST", "IP-DO-CONSOLE"),
                   username=os.environ.get("R36S_USER", "ark"),
                   password=os.environ.get("R36S_PASS", "ark"),
                   timeout=10, allow_agent=False, look_for_keys=False)
    client.get_transport().set_keepalive(15)
    return client


def normalize(info):
    info.mode = 0o755
    info.uid = info.gid = 1000
    info.uname = info.gname = "ark"
    return info


def main():
    action, args = sys.argv[1], sys.argv[2:]
    client = connect()
    if action == "run":
        _, out, err = client.exec_command(args[0])
        sys.stdout.buffer.write(out.read())
        sys.stderr.buffer.write(err.read())
        return out.channel.recv_exit_status()
    if action == "tree":
        local, remote = pathlib.Path(args[0]), shlex.quote(args[1])
        stdin, out, err = client.exec_command(f"mkdir -p {remote} && tar xf - --no-same-owner --no-same-permissions -C {remote}")
        with tarfile.open(fileobj=stdin, mode="w|", bufsize=1 << 16) as archive:
            for entry in sorted(local.iterdir()):
                archive.add(entry, arcname=entry.name, filter=normalize)
        stdin.flush()
        stdin.channel.shutdown_write()
        code = out.channel.recv_exit_status()
        print(err.read().decode("utf-8", "replace")[-2000:], f"tar exit={code}")
        return code
    if action == "get":
        _, out, _ = client.exec_command(f"tar cf - -C {shlex.quote(args[0])} .")
        data = io.BytesIO(out.read())
        with tarfile.open(fileobj=data) as archive:
            archive.extractall(args[1], filter="data")
        return out.channel.recv_exit_status()
    raise SystemExit(__doc__)


if __name__ == "__main__":
    sys.exit(main())
