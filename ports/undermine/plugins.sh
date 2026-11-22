#!/bin/bash
source ~/gk/venv/bin/activate
cd ~/gk/portmaster-unity/convert
G=/mnt/d/Projetos/ports/undermine/game/UnderMine/UnderMine_Data
python -m pmunity plugins "$G" --json /tmp/um-plugins.json 2>&1 | tail -40
python3 -c "
import json; d=json.load(open('/tmp/um-plugins.json'))
print(json.dumps(d.get('fmod'), indent=1)[:3000])
"
