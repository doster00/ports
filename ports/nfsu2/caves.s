/* NFSU2 Recompiled: hand-wired widescreen HUD hooks (guest 0x51d2e5, 0x51ae28, 0x504d5f, 0x4c6589).
   Assembled at 0x4c8f68, over the bodies of the same four hooks inside recomp_hook, which nothing
   reaches (no lifted code passes those ids). Each routine is entered with "bl" from the lifted code,
   in place of one instruction, which it executes itself. */
.text
.globl _start
_start:
/* region A: 0x4c8f68, 28 instructions available */
hud_safe:                       /* widescreen_hud(x16 = &x, x17 = &y), preserving x0-x9 */
    stp x29, x30, [sp, #-96]!
    stp x0, x1, [sp, #16]
    stp x2, x3, [sp, #32]
    stp x4, x5, [sp, #48]
    stp x6, x7, [sp, #64]
    stp x8, x9, [sp, #80]
    mov x0, x16
    mov x1, x17
    bl widescreen_hud
    ldp x0, x1, [sp, #16]
    ldp x2, x3, [sp, #32]
    ldp x4, x5, [sp, #48]
    ldp x6, x7, [sp, #64]
    ldp x8, x9, [sp, #80]
    ldp x29, x30, [sp], #96
    ret
cave1:                          /* guest 0x51d2de, from 0x158777c: w22 = ebx, x21 = guest base */
    str x30, [sp, #-16]!
    add w16, w22, #0x1c
    add x16, x16, x21
    add x17, x16, #4
    bl hud_safe
    add w3, w0, #0x8            /* replaced instruction */
    ldr x30, [sp], #16
    ret
endA:
/* region B: 0x4c91a0, 23 instructions available */
.org 0x4c91a0 - 0x4c8f68
cave3:                          /* guest 0x504d5f, from 0x131cb28 and 0x131cd30: w23 = edx, w21 = esi, x20 = base */
    str s8, [x20, w21, uxtw]    /* replaced instruction: fstp [esi] */
    str x30, [sp, #-32]!
    ldr s0, [x20, w23, uxtw]
    add w16, w23, #4
    ldr s1, [x20, w16, uxtw]
    stp s0, s1, [sp, #16]
    str s0, [sp, #24]
    add x16, sp, #16
    add x17, sp, #20
    bl hud_safe
    ldr s0, [sp, #16]
    ldr s1, [sp, #24]
    fsub s0, s0, s1             /* how far the element moved */
    ldr s1, [x20, w21, uxtw]
    fadd s0, s0, s1
    str s0, [x20, w21, uxtw]
    ldr x30, [sp], #32
    ret
endB:
/* region C: 0x4c921c, 24 instructions available */
.org 0x4c921c - 0x4c8f68
cave2:                          /* guest 0x51ae28, from 0x156cd38: w21 = esp (before add esp,4), x27 = base */
    str w6, [x27, w1, uxtw]     /* replaced instruction: mov [esp+0x64], edx */
    str x30, [sp, #-16]!
    add w16, w21, #0x64
    add x16, x16, x27
    add x17, x16, #4
    bl hud_safe
    ldr x30, [sp], #16
    ret
cave4:                          /* guest 0x4c6589, from 0x10ac7e0: w11 = ecx, w23 = esi, x21 = base */
    str x30, [sp, #-32]!
    add w16, w23, #0x20
    ldr w17, [x21, w16, uxtw]
    stp w11, w17, [sp, #16]
    add x16, sp, #16
    add x17, sp, #20
    bl hud_safe
    ldr w11, [sp, #16]
    str w11, [x21, w10, uxtw]   /* replaced instruction: mov [esp+0x28], ecx */
    ldr x30, [sp], #32
    ret
endC:
