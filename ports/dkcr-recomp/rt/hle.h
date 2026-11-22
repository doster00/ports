// Helpers for native replacements of guest functions. A replacement is the strong definition of
// fn_ADDR (the translated one is weak): HLE(80499ea0) { ... RET(1); }
// PowerPC EABI: integer/pointer arguments in r3..r10, result in r3 (r4 for the low half of a u64),
// floating-point arguments and result in f1..
#pragma once
#include "ppc.h"

#define HLE(addr) void fn_##addr(CPU *c)
#define ARG(n) (c->r[3 + (n)])
#define RET(v) do { c->r[3] = (u32)(v); return; } while (0)

void hle_note_once(const char *fmt, ...);     // logs a given message text only the first time
void hle_log(const char *fmt, ...);
