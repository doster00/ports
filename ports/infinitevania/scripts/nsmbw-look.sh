#!/bin/bash
cd ~/nsmbw 2>/dev/null || { echo "sem ~/nsmbw"; ls ~ | head; exit; }
ls | head -30
ls LICENSE* COPYING* 2>/dev/null; head -5 LICENSE* 2>/dev/null
grep -n -iE "distribut|redistribut|own copy|legally|disc|iso|rom|do not|build" README* 2>/dev/null | head -25
ls projects/nsmbw 2>/dev/null | head; du -sh build-a64-vgx 2>/dev/null
git remote -v 2>/dev/null | head -2
