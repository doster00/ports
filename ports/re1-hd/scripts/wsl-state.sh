#!/bin/bash
ls -la ~/re1-hd-gog 2>&1 | head
ls -d ~/RE1-Remake-Recomp ~/re1-hd* ~/ports-work/* 2>/dev/null
df -h ~ | tail -1; nproc; free -g | head -2
which clang gcc python3 git aarch64-linux-gnu-gcc; clang --version 2>/dev/null | head -1
python3 -c "import capstone, lief; print('capstone', capstone.__version__, 'lief', lief.__version__)" 2>&1
