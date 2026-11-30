import json, os, time, pathlib
p = pathlib.Path('/proc')
pid = int(os.environ['TARGET_PID'])
hz = os.sysconf('SC_CLK_TCK')
def read(path):
    try: return pathlib.Path(path).read_text().strip()
    except OSError: return None
for i in range(100):
    tasks=[]
    for t in (p/str(pid)/'task').glob('*'):
        stat=read(t/'stat')
        if not stat: continue
        s=stat[stat.rfind(')')+2:].split()
        tasks.append(dict(tid=int(t.name),name=read(t/'comm'),state=s[0],ticks=int(s[11])+int(s[12]),wchan=read(t/'wchan'),schedstat=read(t/'schedstat')))
    print(json.dumps(dict(t=time.monotonic(),hz=hz,temp=read('/sys/class/thermal/thermal_zone0/temp'),freq=read('/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq'),tasks=tasks)),flush=True)
    if not tasks: break
    time.sleep(1)
