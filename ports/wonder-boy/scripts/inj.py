import sys, time, evdev
from evdev import ecodes as e
d=evdev.InputDevice('/dev/input/event4')
def press(code):
    t=time.time()
    while time.time()-t<0.35:
        d.write(e.EV_KEY,code,1); d.syn(); time.sleep(0.008)
    d.write(e.EV_KEY,code,0); d.syn()
for a in sys.argv[1:]:
    if a.startswith('w'): time.sleep(float(a[1:]))
    else: press(int(a))
