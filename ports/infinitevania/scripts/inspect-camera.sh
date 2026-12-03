#!/bin/bash
source ~/gk/venv/bin/activate
python3 /mnt/d/Projetos/ports/infinitevania/scripts/inspect-camera.py ~/gk/infinitevania/game/Infinitevania_Data/${1:-level3} 2>&1 | cut -c1-700
