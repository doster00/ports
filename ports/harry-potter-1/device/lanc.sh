#!/bin/bash
# lanc.sh SEG: (no console) abre o port instalado pelo lançador, como o ES faz; aperta A no menu, sai com Select+Start aos SEG s. Volume 0 o tempo todo.
G=/roms/ports/hp1ss; T=${1:-90}; O=~/hp1x/lanc; rm -rf $O; mkdir -p $O; pgrep -x hp1ss >/dev/null && { echo "jogo aberto"; exit 1; }
[ -f $G/port.env ] && cp $G/port.env $O/port.env.antes
printf 'export HP_SHOT="%s/q:*200"\n' $O > /dev/null
echo "export HP_SHOT=$O:*${CADA:-240}" > $G/port.env
( while :; do amixer -q sset Playback 0; sleep 0.5; done ) & V=$!
setsid bash "/roms/ports/Harry Potter and the Sorcerers Stone.sh" > $O/saida.txt 2>&1 < /dev/null &
cat > $O/pad.py <<'P'
import evdev,time,sys
from evdev import ecodes as e
d=next(evdev.InputDevice(p) for p in evdev.list_devices() if 'GO-Super' in evdev.InputDevice(p).name); T=float(sys.argv[1]); t0=time.time()
def hit(at,*ks,h=.15):
    while time.time()-t0<at: time.sleep(.02)
    for k in ks: d.write(e.EV_KEY,k,1)
    d.syn(); time.sleep(h)
    for k in ks: d.write(e.EV_KEY,k,0)
    d.syn(); print('%.1f'%(time.time()-t0),ks,flush=True)
A=e.BTN_EAST; ST=e.BTN_TRIGGER_HAPPY2; SE=e.BTN_TRIGGER_HAPPY1
hit(12,A)
for t in (24,27,30,40,43,46,49): hit(t,ST)
for t in (55,60,65,70): hit(t,A)
hit(T,SE,ST,h=.6)
P
sudo python3 $O/pad.py $T > $O/pad.txt 2>&1 &
sleep 9; [ -c /dev/fb0 ] && cat /dev/fb0 > $O/menu.fb; ps aux | grep -c "[p]ortmenu.py" > $O/menu.n
sleep $((T-9+25)); pgrep -x hp1ss > /dev/null && { echo "NAO SAIU: encerro"; pkill -x hp1ss; sleep 6; }
rm -f $G/port.env; [ -f $O/port.env.antes ] && cp $O/port.env.antes $G/port.env
cp $G/log.txt $G/menu.txt $O/ 2>/dev/null; sleep 12; kill $V; echo "ES $(systemctl is-active emulationstation) vol $(amixer sget Playback | grep -o '[0-9]*%' | head -1) menu $(cat $O/menu.n)"; cat $O/pad.txt; grep -v '^\[hp1\]' $O/log.txt | head -40; grep '^\[hp1\]' $O/log.txt | tail -4; cat $O/menu.txt; tail -5 $O/saida.txt; find $G/saves $G/gamedata -maxdepth 4 -newer $O/pad.py | head
