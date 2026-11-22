#!/bin/bash
set -eu
python3 - <<'PY'
from pathlib import Path
import re
path=Path('/roms/ports/gow-collection-vita/NEXTOSCONTROLLERS.gptk')
text=path.read_text()
old={'A':'vita.circle','B':'vita.cross','X':'vita.triangle','Y':'vita.square'}
new={'A':'vita.cross','B':'vita.circle','X':'vita.square','Y':'vita.triangle'}
for key,value in old.items():
    assert re.findall(r'^'+key+r' = (.+)$',text,re.M)==[value,value], 'Unexpected mapping: '+key
backup=path.with_name(path.name+'.before-rg52-face-swap')
with backup.open('x') as stream:
    stream.write(text)
for key,value in new.items():
    text=re.sub(r'^'+key+r' = .+$',key+' = '+value,text,flags=re.M)
text='# RG52 face correction: A/B and X/Y swapped in menu and gameplay.\n'+text
path.write_text(text)
for key,value in new.items():
    assert re.findall(r'^'+key+r' = (.+)$',path.read_text(),re.M)==[value,value]
print('Updated menu and gameplay: A=cross B=circle X=square Y=triangle')
print('Backup:',backup)
PY
