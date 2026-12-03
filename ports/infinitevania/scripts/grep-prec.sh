#!/bin/bash
cd ~/gk/portmaster-unity/docs
grep -n -iE "mediump|precision" *.md | cut -c1-500 | head -20
