#!/bin/bash
cd ~/gk/portmaster-unity/docs
grep -n -iE "swap interval|UA_SWAP|SwapInterval|UA_PRESENT_THREAD|half the refresh|every other" runtime.md profiling.md | cut -c1-900 | head -14
