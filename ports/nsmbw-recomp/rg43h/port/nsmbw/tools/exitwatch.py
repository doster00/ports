#!/usr/bin/env python3
"""Fecha o jogo com SELECT+START segurados ~0,5 s. Registra no log cada tecla apertada (para mapear).
Lê /dev/input/event* direto (struct input_event de 64 bits: 24 bytes)."""
import os, select, signal, struct, sys, time

pid = int(sys.argv[1])
FMT = "llHHi"
SZ = struct.calcsize(FMT)
EV_KEY = 1
SELECT = {314, 158, 412}   # BTN_SELECT, KEY_BACK, KEY_PREVIOUS (varia por aparelho)
START = {315, 139, 28}     # BTN_START, KEY_MENU, KEY_ENTER

buttons = {}
for n in sorted(os.listdir("/dev/input")):
    if n.startswith("event"):
        try:
            fd = os.open("/dev/input/" + n, os.O_RDONLY | os.O_NONBLOCK)
        except OSError:
            continue
        try:
            with open(f"/sys/class/input/{n}/device/name", encoding="utf-8") as device:
                name = device.read().strip()
        except OSError:
            name = ""
        buttons[fd] = (SELECT | {704}, START | {705}) if name == "GO-Super Gamepad" else (SELECT, START)

down = {fd: set() for fd in buttons}
since = None
while True:
    try:
        os.kill(pid, 0)
    except OSError:
        break
    r, _, _ = select.select(buttons, [], [], 0.2)
    for fd in r:
        try:
            data = os.read(fd, SZ * 64)
        except OSError:
            continue
        for i in range(0, len(data) - SZ + 1, SZ):
            _, _, typ, code, val = struct.unpack_from(FMT, data, i)
            if typ != EV_KEY:
                continue
            if val == 1:
                down[fd].add(code)
                print(f"[tecla] {code}", flush=True)
            elif val == 0:
                down[fd].discard(code)
    if any(down[fd] & back and down[fd] & start for fd, (back, start) in buttons.items()):
        since = since or time.monotonic()
        if time.monotonic() - since > 0.5:
            print("[nsmbw] SELECT+START: fechando", flush=True)
            os.kill(pid, signal.SIGTERM)
            time.sleep(2)
            try:
                os.kill(pid, signal.SIGKILL)
            except OSError:
                pass
            break
    else:
        since = None
