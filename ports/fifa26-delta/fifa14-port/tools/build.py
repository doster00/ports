#!/usr/bin/env python3
"""Builds libfifa14.so (ARM 32-bit hard-float, glibc 2.28 baseline) with zig cc.
   pip install ziglang==0.13.0"""
import subprocess
import sys
from pathlib import Path

R = Path(__file__).resolve().parents[1]
OUT = R / 'build'
OUT.mkdir(exist_ok=True)
SOURCES = ['host.c', 'controls.c', 'storage.c', 'wide.c', 'speech.c', 'numeric.c', 'display.c',
           'fullscreen.c', 'portfps.c', 'largefile.c']
cmd = [sys.executable, '-m', 'ziglang', 'cc', '-target', 'arm-linux-gnueabihf.2.28', '-mcpu=cortex_a7',
       '-O2', '-fno-builtin', '-shared', '-fPIC', '-Wno-incompatible-function-pointer-types',
       '-I', str(R / 'include'), '-I', str(R / 'src')]
cmd += [str(R / 'src' / s) for s in SOURCES]
cmd += ['-o', str(OUT / 'libfifa14.so'), '-ldl', '-lpthread', '-lm']
subprocess.run(cmd, check=True)
print('built', OUT / 'libfifa14.so', (OUT / 'libfifa14.so').stat().st_size, 'bytes')
