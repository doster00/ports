#!/bin/bash
cd /mnt/d/Projetos/ports/pipistrello/muse-handoff/pipistrello/build && python3 -I build-local.py 2>&1 | grep -E "error|^ok"
