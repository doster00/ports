#!/usr/bin/env python3
"""NFSU2 Recompiled (nfsu2.aarch64, sha1 a2782d72...): widescreen 2D layer for 16:9 screens.

This build has the widescreen hooks of ThirteenAG's fix (recomp_hook), but the lifted code never
reaches several of them, so on a wide screen menus, loading screens and the race HUD are drawn in
4:3 against the left edge. Two groups of patches put that right:

1. Screen centre. Seven lifted functions hold the hard-coded centre 320.0; the hooks that replace
   it (guest 0x50b099, 0x51b05f, 0x53655c, 0x536ca5...) are never called, so the constant itself
   is patched:  mov wN, #0x43a00000 (320.0)  ->  mov wN, #0x43d50000 (426.0).
   426.0 is the 16:9 centre (426.67) to within one pixel; other aspect ratios need another value.
2. HUD elements to the screen edges (HUD_PATCHES): the four hooks that apply the per-element offsets
   of widescreen/NFSUnderground2.WidescreenFix.dat are wired by hand (see caves.s).

usage: patch169.py apply|restore
"""
import hashlib
import os
import shutil
import sys

BIN = '/roms/ports/nfsu2/nfsu2.aarch64'
ORIG = BIN + '.orig'
ORIG_SHA1 = 'a2782d724d9eb5fc96474c5a6ca451864aaa4e8b'
# Per-element HUD offsets (the .dat table): the four hooks that apply them (guest 0x51d2e5, 0x51ae28,
# 0x504d5f, 0x4c6589) are never reached either. Each one is wired by hand: one instruction of the lifted
# code becomes a "bl" to a small routine written over the hooks' own bodies inside recomp_hook, and the
# routine calls widescreen_hud. Source of the routines: caves.s, assembled by mk.py (this list is its output).
HUD_PATCHES = [
    (0x00c8f68, bytes.fromhex('40730490003847f94b7304904ad03bd56b4d47f94a01008be1130091e00300914c0d40b96d0140f98e7100118c810011a3496eb8a2496cb86100271e4000271ee103002d85feff97e0074029a0492eb8600140f901482cb8400d40b9610140f9'),
                bytes.fromhex('fd7bbaa9e00701a9e20f02a9e41703a9e61f04a9e82705a9e00310aae10311aa8efeff97e00741a9e20f42a9e41743a9e61f44a9e82745a9fd7bc6a8c0035fd6fe0f1ff8d07200111002158b11120091ecffff9703200011fe0741f8c0035fd6')),   # routines A at 0x4c8f68
    (0x00c91a0, bytes.fromhex('217304f0213847f92b7304f040d03bd56b4d47f90000018be11300910a1040b96c0140f94d8101114a910111e003009183496db882496ab86100271e4000271ee103002df7fdff97'),
                bytes.fromhex('884a35bcfe0f1ef8804a77bcf0120011814a70bce007022de01b00bdf0430091f153009169ffff97e01340bde11b40bd0038211e814a75bc0028211e804a35bcfe0742f8c0035fd6')),   # routines B at 0x4c91a0
    (0x00c921c, bytes.fromhex('207304f0003847f9227304f04bd03bd5424c47f96b01008be1130091e0030091630940b94a0040f964100011424963b8434964b86000271e4400271ee403002dd9fdff97601540b9e00340bd'),
                bytes.fromhex('664b21b8fe0f1ff8b092011110021b8b111200914effff97fe0741f8c0035fd6fe0f1ef8f0820011b14a70b8eb470229f0430091f153009145ffff97eb1340b9ab4a2ab8fe0742f8c0035fd6')),   # routines C at 0x4c921c
    (0x118777c, bytes.fromhex('03200011'),
                bytes.fromhex('0b06bd97')),   # bl cave1 at 0x158777c
    (0x0f1cb28, bytes.fromhex('884a35bc'),
                bytes.fromhex('9eb1c697')),   # bl cave3 at 0x131cb28
    (0x0f1cd30, bytes.fromhex('884a35bc'),
                bytes.fromhex('1cb1c697')),   # bl cave3 at 0x131cd30
    (0x116cd38, bytes.fromhex('664b21b8'),
                bytes.fromhex('3971bd97')),   # bl cave2 at 0x156cd38
    (0x0cac7e0, bytes.fromhex('ab4a2ab8'),
                bytes.fromhex('9772d097')),   # bl cave4 at 0x10ac7e0
    (0x00c8f64, bytes.fromhex('61110054'),
                bytes.fromhex('8b000014')),   # b 0x4c9190 (id no longer dispatched) at 0x4c8f64
    (0x00c919c, bytes.fromhex('61e8ff54'),
                bytes.fromhex('43ffff17')),   # b 0x4c8ea8 (id no longer dispatched) at 0x4c919c
    (0x00c9218, bytes.fromhex('61080054'),
                bytes.fromhex('43000014')),   # b 0x4c9324 (id no longer dispatched) at 0x4c9218
]

PATCHES = [(0x10df760, bytes.fromhex('0c74a852'), bytes.fromhex('ac7aa852')),   # sub_0050B000 (guest 0x50b08e)
           (0x116dbd8, bytes.fromhex('0a74a852'), bytes.fromhex('aa7aa852')),   # sub_0051B030 (guest 0x51b054)
           # front-end objects: same story for the hooks at guest 0x53655c and 0x536ca5
           (0x133265c, bytes.fromhex('0d74a852'), bytes.fromhex('ad7aa852')),   # sub_005364E0 (guest 0x536554)
           (0x1334e88, bytes.fromhex('0d74a852'), bytes.fromhex('ad7aa852')),   # sub_00536BF0 (guest 0x536c9d)
           # the other two front-end object paths (sprites: dial, minimap) and the global centre
           (0x1333098, bytes.fromhex('0c74a852'), bytes.fromhex('ac7aa852')),   # sub_005366E0 (guest 0x536722)
           (0x1333e08, bytes.fromhex('0c74a852'), bytes.fromhex('ac7aa852')),   # sub_00536910 (guest 0x536952)
           (0x09c7338, bytes.fromhex('0674a852'), bytes.fromhex('a67aa852')),   # sub_0048B470 (guest 0x48b5ca)
           ] + HUD_PATCHES


def sha1(path):
    h = hashlib.sha1()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    action = sys.argv[1] if len(sys.argv) > 1 else ''
    if action == 'restore':
        if not os.path.isfile(ORIG):
            sys.exit('sem copia original (%s)' % ORIG)
        shutil.copy2(ORIG, BIN)
        print('original restaurado:', sha1(BIN))
        return
    if action != 'apply':
        sys.exit('uso: patch169.py apply|restore')
    # always start from the untouched binary, so the patch list can grow between runs
    if os.path.isfile(ORIG):
        if sha1(ORIG) != ORIG_SHA1:
            sys.exit('a copia original nao e o binario esperado; nada alterado')
        shutil.copy2(ORIG, BIN)
    elif sha1(BIN) == ORIG_SHA1:
        shutil.copy2(BIN, ORIG)
    else:
        sys.exit('binario diferente do esperado e sem copia original; nada alterado')
    with open(BIN, 'rb') as f:
        for off, old, new in PATCHES:
            f.seek(off)
            if f.read(len(old)) != old or len(old) != len(new):
                sys.exit('instrucao inesperada em %#x; nada alterado' % off)
    with open(BIN, 'r+b') as f:
        for off, old, new in PATCHES:
            f.seek(off)
            f.write(new)
        f.flush()
        os.fsync(f.fileno())
    print('aplicado:', sha1(BIN), '(original em %s)' % ORIG)


if __name__ == '__main__':
    main()
