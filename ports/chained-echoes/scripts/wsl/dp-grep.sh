#!/bin/bash
cd ~/sw/droidplay-core; grep -rhoE 'getenv\("DM_[A-Z_]*(SHOT|CAPT|DUMP|PNG|SNAP)[A-Z_]*"\)' dm | sort -u | head
