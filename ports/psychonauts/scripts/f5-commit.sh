#!/bin/bash
set -e
cd ~/work/psychonauts-nx
G="git -c user.name=doster00 -c user.email=doster00@users.noreply.github.com"
T="

Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>"
git status --short
$G add tools/validation/validate_sh2_calls.py runtime/guest/fast_functions/recomp_types.h
$G commit -q -m "linux-arm64: build the translated code with clang (no cc1 digest, no __builtin_shuffle)

clang answers -print-prog-name=cc1 with the bare name: digest only tools that exist.
recomp_types.h (fast functions): shufps/unpcklps by lanes under clang, which has no
__builtin_shuffle with a run-time mask; GCC keeps the vector form.$T"
chmod +x tools/linux/a64cc
$G add tools/linux/a64cc tools/pipeline/arm64_audit.py tools/linux/build_game.py
$G commit -q -m "linux-arm64: compile C with the cross GCC on the trixie headers (tools/linux/a64cc)

The whole game compiled by clang stops in the C runtime's start-up: exit 97 at the guest SEH
epilogue check of 0x6ED1D6 (fs:[0] != ebp-16), under qemu-aarch64. Compiled by
aarch64-linux-gnu-gcc 15 (-nostdinc, the sysroot's include folders; link with clang + lld)
the same program runs to the title. PSY_LINUX_CC=clang keeps clang for C.
build_game.py: the program is written 0755 (copyfile dropped the mode and qemu-aarch64 exits 1
without a word on a file without +x).$T"
$G add runtime/linux/d3d9_platform_kmsdrm.c
$G commit -q -m "linux platform: diagnosis off the console (PSYNX_SDL_VIDEODRIVER, PSYNX_WINDOW_SIZE)

PSYNX_SDL_VIDEODRIVER picks SDL's video driver (x11/wayland on a PC or under qemu),
PSYNX_WINDOW_SIZE=WxH a window of that size standing for the panel, PSYCHONAUTS_WINDOW_HIDDEN
hides it. Without them nothing changes: the panel's mode, fullscreen, SDL's driver (KMSDRM).$T"
git log --oneline -5; git status --short
