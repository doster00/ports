#!/bin/bash
set -e
cd ~/work/psychonauts-nx
G="git -c user.name=doster00 -c user.email=doster00@users.noreply.github.com"
chmod +x tools/linux/add_profile_slots.py
$G add tools/linux/add_profile_slots.py
$G commit -q -m "linux: profile slots for a fresh Steam install (tools/linux/add_profile_slots.py)

The game writes Profiles\\Profile N\\... and never makes those folders (no CreateDirectoryA path);
a played PC install or Steam Cloud has them, a fresh install does not, and creating the first
profile stopped in cpp_open_userdata (qemu-aarch64, 2026-12-22). The script adds the three empty
folders to the game folder and to its capture (rows made from the capture's Documents entries),
before tools/linux/build_game.py; the launcher makes the same folders in gamedata/ when missing.

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
git log --oneline -2; git status --short | head
