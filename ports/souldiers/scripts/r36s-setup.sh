#!/bin/bash
# No aparelho: roda o setup do port sem o patcher, numa unidade systemd (sobrevive a queda do SSH). ES fechado; volta no fim com volume 0.
if [ -z "$SETUPRUN" ]; then
  sudo systemctl reset-failed sosetup 2>/dev/null; amixer -q sset Playback 0%
  exec sudo systemd-run --quiet --wait --unit=sosetup --uid=ark --setenv=SETUPRUN=1 --setenv=HOME=/home/ark -p RuntimeMaxSec=10800 \
    -p ExecStopPost="+/bin/bash -c 'perfnorm >/dev/null 2>&1; amixer -q sset Playback 0%; systemctl start emulationstation; for i in 1 2 3 4 5 6; do amixer -q sset Playback 0%; sleep 1; done'" \
    /bin/bash "$(readlink -f "$0")"
fi
sudo systemctl stop emulationstation
for c in /opt/system/Tools/PortMaster /opt/tools/PortMaster $HOME/.local/share/PortMaster /roms/ports/PortMaster; do [ -f $c/control.txt ] && controlfolder=$c && break; done
export controlfolder DEVICE_ARCH=aarch64 GAMEDIR=/roms/ports/souldiers
s=$(date +%s); bash $GAMEDIR/setup/patchscript > /tmp/so-setup.log 2>&1; echo "rc=$? em $(( $(date +%s)-s )) s" >> /tmp/so-setup.log
