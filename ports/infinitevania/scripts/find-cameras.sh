#!/bin/bash
source ~/gk/venv/bin/activate
python3 /mnt/d/Projetos/ports/infinitevania/scripts/find-cameras.py ~/gk/infinitevania/game/Infinitevania_Data 2>&1 | head -80
