#!/usr/bin/env python3
"""Injects pad events into the RG52's own joystick node (run as root).
usage: pad.py list | pad.py <step>...   step = NAME[:seconds] (press) | +NAME | -NAME | w:seconds
NAME = evdev key name without BTN_ (SOUTH, EAST, START, DPAD_DOWN...)"""
import sys, time
from evdev import InputDevice, ecodes as e
d = InputDevice('/dev/input/event4')
if sys.argv[1] == 'list':
    print(d.name, d.capabilities(verbose=True)); sys.exit()
def key(n, v):
    d.write(e.EV_KEY, getattr(e, 'BTN_' + n), v); d.write(e.EV_SYN, e.SYN_REPORT, 0)
for s in sys.argv[1:]:
    if s.startswith('w:'): time.sleep(float(s[2:])); continue
    if s.startswith('a:'):
        _, n, v = s.split(':'); d.write(e.EV_ABS, getattr(e, 'ABS_' + n), int(v)); d.write(e.EV_SYN, e.SYN_REPORT, 0); time.sleep(0.05); continue
    if s[0] in '+-': key(s[1:], 1 if s[0] == '+' else 0); time.sleep(0.05); continue
    n, _, t = s.partition(':')
    key(n, 1); time.sleep(float(t or 0.12)); key(n, 0); time.sleep(0.35)
