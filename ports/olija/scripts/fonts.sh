source ~/gk/venv/bin/activate
export PYTHONPATH=~/gk/portmaster-unity/convert
python /mnt/d/Projetos/ports/olija/scripts/fonts.py ~/gk/olija/game/Olija_Data 2>&1 | grep -v Warning | sort | head -80
