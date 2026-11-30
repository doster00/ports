# Injeta botões no controle físico (evdev). Uso: python3 press.py <espera_s> <codigo> [<espera_s> <codigo> ...]
# Códigos do rk3562-joystick: 304 A(sul) 305 B 307 X 308 Y 310 L1 311 R1 314 Select 315 Start 544-547 d-pad cima/baixo/esq/dir
import struct, sys, time
EV_KEY, EV_SYN = 1, 0
f = open('/dev/input/event4', 'wb', buffering=0)
def ev(t, c, v):
    s = time.time()
    f.write(struct.pack('llHHi', int(s), int((s % 1) * 1e6), t, c, v))
args = sys.argv[1:]
for i in range(0, len(args), 2):
    time.sleep(float(args[i]))
    code = int(args[i + 1])
    ev(EV_KEY, code, 1); ev(EV_SYN, 0, 0); time.sleep(0.12)
    ev(EV_KEY, code, 0); ev(EV_SYN, 0, 0)
    print('apertou', code, flush=True)
