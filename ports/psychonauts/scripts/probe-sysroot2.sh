#!/bin/bash
S=$HOME/work/sysroot-trixie-arm64-psy
ls -la --time-style=full-iso $HOME/work | grep psy
ls $S/usr/lib/aarch64-linux-gnu 2>/dev/null | grep -iE "sdl2|avcodec|openal" | head; ls $S/usr/include 2>/dev/null | grep -i sdl
