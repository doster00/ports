#!/bin/bash
cd ~/gk/pmu-main && git diff > /mnt/d/Projetos/ports/dredge/src/pmunity-dredge-fixes.patch && git diff --stat | tail -1
