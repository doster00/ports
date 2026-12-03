#!/usr/bin/env python3
# exitwatch.py <pid>: closes the game with SELECT held + START pressed twice (within 1.5 s),
# the usual exit on these handhelds. SELECT/START come from SDL_GAMECONTROLLERCONFIG
# (back:bN, start:bN), turned into evdev key codes the way SDL numbers buttons.
import os, re, select, signal, struct, sys, time

pid = int(sys.argv[1])
EV_KEY = 1
FMT = "llHHi"
SIZE = struct.calcsize(FMT)
BTN_JOYSTICK, KEY_MAX = 0x120, 0x2FF


def joystick_event():
    dev = open("/proc/bus/input/devices").read().split("\n\n")
    for block in dev:
        m = re.search(r"H: Handlers=.*\bjs\d+.*\b(event\d+)", block)
        if m:
            return m.group(1)
    return None


def key_codes(ev):
    words = open("/sys/class/input/%s/device/capabilities/key" % ev).read().split()
    bits = 0
    for w in words:
        bits = (bits << 64) | int(w, 16)
    have = lambda c: (bits >> c) & 1
    # SDL: BTN_JOYSTICK..KEY_MAX first, then 0..BTN_JOYSTICK
    return [c for c in range(BTN_JOYSTICK, KEY_MAX + 1) if have(c)] + \
           [c for c in range(0, BTN_JOYSTICK) if have(c)]


def alive():
    try:
        os.kill(pid, 0)
        return True
    except OSError:
        return False


ev = joystick_event()
if not ev:
    sys.exit(0)
codes = key_codes(ev)
cfg = os.environ.get("SDL_GAMECONTROLLERCONFIG", "")
def code_of(name, default):
    m = re.search(r"\b%s:b(\d+)" % name, cfg)
    if m and int(m.group(1)) < len(codes):
        return codes[int(m.group(1))]
    return default
SEL, START = code_of("back", 314), code_of("start", 315)
print("exitwatch: %s, select %d, start %d" % (ev, SEL, START), flush=True)

fd = os.open("/dev/input/" + ev, os.O_RDONLY | os.O_NONBLOCK)
sel_down, presses = False, []
while alive():
    r, _, _ = select.select([fd], [], [], 1.0)
    if not r:
        continue
    try:
        data = os.read(fd, SIZE * 64)
    except BlockingIOError:
        continue
    for i in range(0, len(data) - SIZE + 1, SIZE):
        _, _, typ, code, val = struct.unpack(FMT, data[i:i + SIZE])
        if typ != EV_KEY:
            continue
        if code == SEL:
            sel_down = val != 0
            if not sel_down:
                presses = []
        elif code == START and val == 1 and sel_down:
            now = time.monotonic()
            presses = [t for t in presses if now - t < 1.5] + [now]
            if len(presses) >= 2:
                print("exitwatch: SELECT + START x2, closing", flush=True)
                os.kill(pid, signal.SIGTERM)
                for _ in range(30):
                    time.sleep(0.1)
                    if not alive():
                        sys.exit(0)
                os.kill(pid, signal.SIGKILL)
                sys.exit(0)
