#!/usr/bin/env python3
"""Exit this game when both buttons on the RG52's built-in pad are pressed."""
import os
import select
import signal
import struct
import sys
from pathlib import Path

def watch(pid):
    event = struct.Struct("@llHHi")
    buttons = {314, 315}  # BTN_SELECT and BTN_START
    for entry in Path("/sys/class/input").glob("event*"):
        if (entry / "device/name").read_text().strip() == "rk3562-joystick":
            break
    else:
        return
    held = set()
    with open("/dev/input/" + entry.name, "rb", buffering=0) as pad:
        while Path("/proc", str(pid)).exists():
            if not select.select([pad], [], [], 1)[0]:
                continue
            data = pad.read(event.size * 32)
            if not data:
                return
            for _, _, kind, code, value in event.iter_unpack(data):
                if kind == 0 and code == 3:  # SYN_DROPPED
                    held.clear()
                if kind != 1 or code not in buttons:
                    continue
                if value == 0:
                    held.discard(code)
                elif value == 1:
                    held.add(code)
                if held == buttons:
                    target = Path("/proc", str(pid))
                    if (target / "comm").read_text().strip() == "ua_host" and (target / "cwd").resolve() == Path.cwd().resolve():
                        os.kill(pid, signal.SIGTERM)
                        print("[graveyardkeeper] Select + Start", flush=True)
                    return

if __name__ == "__main__":
    watch(int(sys.argv[1]))
