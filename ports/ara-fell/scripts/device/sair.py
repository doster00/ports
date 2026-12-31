# segura Select+Start por 1 s aos <s> segundos (teste da saida). uso: sair.py <s>
import sys,time,evdev
from evdev import ecodes as e
d=next(evdev.InputDevice(p) for p in evdev.list_devices() if "Gamepad" in evdev.InputDevice(p).name)
time.sleep(float(sys.argv[1])); t=time.time()+1
while time.time()<t:
    for k in (e.BTN_TRIGGER_HAPPY1,e.BTN_TRIGGER_HAPPY2): d.write(e.EV_KEY,k,1)
    d.syn(); time.sleep(.01)
for k in (e.BTN_TRIGGER_HAPPY1,e.BTN_TRIGGER_HAPPY2): d.write(e.EV_KEY,k,0)
d.syn()
