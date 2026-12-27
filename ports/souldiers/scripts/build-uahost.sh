#!/bin/bash
# WSL: compila o ua_host armv7 do port (copia de ~/gk/pmu-armhf/runtime em ~/gk/pmu-souldiers)
set -e
cd ~/gk/pmu-souldiers/runtime/host; python3 /mnt/d/Projetos/ports/souldiers/src/ua_host-winpad.py input.c
python3 /mnt/d/Projetos/ports/souldiers/src/ua_host-videoalpha.py glhooks.c   # video branco (23/12/2026)
python3 /mnt/d/Projetos/ports/souldiers/src/ua_host-presentaspect.py .   # thread de apresentacao com UA_ASPECT + UA_FRAME_LOG (24/12/2026)
grep -n "1.f : \|? 0.f" input.c | head
bash build.sh > /tmp/so-uahost.log 2>&1 || { tail -30 /tmp/so-uahost.log; exit 1; }
grep -i -E "input.c.*(warning|error)" /tmp/so-uahost.log || true; ls -la out/ua_host; sha256sum out/ua_host; mkdir -p /mnt/d/Projetos/ports/souldiers/build; cp out/ua_host /mnt/d/Projetos/ports/souldiers/build/; cp out/ua_host.debug /mnt/d/Projetos/ports/souldiers/build/
