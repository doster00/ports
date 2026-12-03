#!/bin/bash
cd ~/gk/portmaster-unity/docs
grep -n -E "UA_FRAME_LOCK|UA_LOCKSTEP|UA_FRAME_PACE|UA_PRESENT_PACE|UA_SDL_PACE" *.md | cut -c1-1500 | head -10
