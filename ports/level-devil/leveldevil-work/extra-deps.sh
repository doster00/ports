#!/bin/bash
set -eu
cd /mnt/d/Projetos/claude/leveldevil-work/deps
apt download libglu1-mesa libopengl0
for package in libglu*.deb libopengl*.deb; do dpkg-deb -x "$package" extracted; done
bash ../pc-graphics-test.sh
