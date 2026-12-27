#!/bin/bash
tr -d '\r' < /mnt/d/Projetos/ports/okko/scripts/package.sh > /tmp/ok.sh && bash /tmp/ok.sh 2>&1 | tail -14 || exit 1
bash /mnt/d/Projetos/ports/okko/scripts/clean-rehearse.sh
tr -d '\r' < /mnt/d/Projetos/ports/okko/scripts/rehearse.sh > /tmp/okr.sh && bash /tmp/okr.sh 2>&1 | tail -12
grep -n -E "^== |error|FAIL|Okko:|done in|verify" ~/gk/okko/rehearse/roms/ports/okko/patchlog.txt | tail -30
