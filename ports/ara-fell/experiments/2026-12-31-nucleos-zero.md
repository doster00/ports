# 31/12/2026: Unity via 0 núcleos e vazava JobGroups

- Sintoma: RSS +~6,7 MB/min sem parar (255→420 MB em 20 min); pilhas (`src/leakstacks.py`) em `JobQueue::CreateGroup`.
- `strace`: `openat("/proc/cpuinfo") = 19`, logo depois `read(0, "", 1023) = 0`. A libstdc++ (gnustl) dentro da libunity lê
  `FILE::_file` da bionic (short em +14); no `FILE` da glibc isso é outro campo (0) e o `_fileno` está em +56.
- Correção: `src/procfix.py` → `bionic_file_on_load` em `unityhooks.c`: 8 `ldrsh.w rX,[rY,#14]` → `#56`. Desligar: `UA_BIONIC_FILE=0`.
- R36S, mesma cena, 400 s: `Cores = 4, Memory = 895mb`; RSS 277→278 MB; 47–48 fps (igual a antes). `ua_host` 9437275b…29b6.
