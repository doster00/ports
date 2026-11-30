#!/bin/bash
set -eu
cd ~/nsmbw/base-vgx
git rev-parse HEAD
git status --short
grep -nE 'GXV_COPYRUN|GXV_GLSTATS|GXV_TIM|getenv|FrontPresent|DrawDone' runtime/src/hle/gx_vgx/nsmbw_vgx.cpp | head -100
grep -RnE 'GXV_COPYRUN|GXV_GLSTATS' third_party/vgx/src
ls -d ~/nsmbw/build* ~/nsmbw/*pgo* 2>/dev/null || true
