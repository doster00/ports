#!/bin/bash
set -e
cd ~/work/psychonauts-nx
F=build/fixtures/phase25
[ -f $F/windows-game-find.json.orig ] || cp -p $F/windows-game-find.json $F/windows-game-find.json.orig
[ -f $F/namespace-identity.json.orig ] || cp -p $F/namespace-identity.json $F/namespace-identity.json.orig
python3 tools/linux/add_profile_slots.py
ls -la game/Profiles
PYTHONPATH=.:build/recomp-deps python3 -c "from tools.contracts import directory_contract as D; r=D.load(); print('load ok', len(r['directories']))"
