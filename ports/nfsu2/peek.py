#!/usr/bin/env python3
"""Reads the widescreen state of a running nfsu2.aarch64 (run as root)."""
import struct
import subprocess
import sys

pid = int(subprocess.check_output(['pgrep', '-x', 'nfsu2.aarch64']).split()[0])
mem = open('/proc/%d/mem' % pid, 'rb', 0)


def rd(addr, n):
    mem.seek(addr)
    return mem.read(n)


def u32(a): return struct.unpack('<I', rd(a, 4))[0]
def f32(a): return struct.unpack('<f', rd(a, 4))[0]
def u64(a): return struct.unpack('<Q', rd(a, 8))[0]


print('pid', pid)
print('s_hud_count', u32(0xb80ef10), 's_hud_offset', f32(0xb80ef14), 'minimap_off', f32(0xb80ef18), 'enabled', u32(0xb80ef1c), 'frame', f32(0xb80ef20))
print('s_aspect', f32(0x9332088), 's_hud_pos_x', f32(0x933208c), 's_fov_scale', f32(0x9332098), 'w?', f32(0x9332080), 'h?', f32(0x9332084))
print('rotation', u32(0x933c064))
ptr = u64(0x9330000 + 3736)
base = u64(ptr)
print('guest base ptr %#x -> base %#x' % (ptr, base))
for a, want in ((0x79ac0c, 'hud scale x (2/640=0.003125; 16:9 -> 0.00234)'), (0x797d50, 'centro (320; 16:9 -> 426.67)'),
                (0x797d58, 'largura (640; 16:9 -> 853.33)'), (0x7fa3c0, '79 -> 185.67'), (0x7fa3c4, '73 -> 60')):
    try:
        print('guest %#x = %r   %s' % (a, f32(base + a), want))
    except OSError as e:
        print('guest %#x: %s' % (a, e))
# first HUD entries as loaded
for i in range(3):
    print('entry', i, struct.unpack('<4f', rd(0xb80f028 + i * 16, 16)))
