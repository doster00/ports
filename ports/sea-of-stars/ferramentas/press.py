# injeta botoes no controle embutido: python3 press.py start|a|b|x|y|up|down|left|right [vezes]
import struct, sys, time
codes = {'a': 305, 'b': 304, 'x': 307, 'y': 308, 'start': 315, 'select': 314,
         'up': 544, 'down': 545, 'left': 546, 'right': 547, 'south': 304, 'east': 305}
dev = '/dev/input/event4'
def ev(f, t, c, v):
    now = time.time(); f.write(struct.pack('qqHHi', int(now), int((now % 1) * 1e6), t, c, v)); f.flush()
with open(dev, 'wb', buffering=0) as f:
    for _ in range(int(sys.argv[2]) if len(sys.argv) > 2 else 1):
        c = codes[sys.argv[1]]
        ev(f, 1, c, 1); ev(f, 0, 0, 0); time.sleep(0.15)
        ev(f, 1, c, 0); ev(f, 0, 0, 0); time.sleep(0.35)
