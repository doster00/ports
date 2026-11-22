// libm for the guest: the game module's math imports (30 unresolved on the 08/11/2026 run:
// fmod, pow, sinf, atan2...). gmloader-next takes libm.so from GameMaker APKs; this APK has
// none, and bionic's and glibc's libm share the AArch64 ABI, so the host's functions serve.
// A wider list than what was missing, so the next module does not stop on the next one.
#include <math.h>
#include <stdint.h>
#include "platform.h"
#include "so_util.h"

#define D1(n) { #n, (uintptr_t)static_cast<double (*)(double)>(&::n) }
#define F1(n) { #n, (uintptr_t)static_cast<float (*)(float)>(&::n) }
#define D2(n) { #n, (uintptr_t)static_cast<double (*)(double, double)>(&::n) }
#define F2(n) { #n, (uintptr_t)static_cast<float (*)(float, float)>(&::n) }

DynLibFunction symtable_hd_libm[] = {
    D1(sin), D1(cos), D1(tan), D1(asin), D1(acos), D1(atan), D1(sinh), D1(cosh), D1(tanh),
    D1(asinh), D1(acosh), D1(atanh), D1(exp), D1(exp2), D1(expm1), D1(log), D1(log10), D1(log2),
    D1(log1p), D1(sqrt), D1(cbrt), D1(floor), D1(ceil), D1(round), D1(trunc), D1(fabs), D1(rint),
    D1(nearbyint), D1(erf), D1(erfc), D1(tgamma), D1(lgamma), D1(logb),
    F1(sinf), F1(cosf), F1(tanf), F1(asinf), F1(acosf), F1(atanf), F1(sinhf), F1(coshf), F1(tanhf),
    F1(expf), F1(exp2f), F1(expm1f), F1(logf), F1(log10f), F1(log2f), F1(log1pf), F1(sqrtf),
    F1(cbrtf), F1(floorf), F1(ceilf), F1(roundf), F1(truncf), F1(fabsf), F1(rintf), F1(nearbyintf),
    D2(atan2), D2(pow), D2(fmod), D2(hypot), D2(fmin), D2(fmax), D2(copysign), D2(remainder), D2(fdim),
    F2(atan2f), F2(powf), F2(fmodf), F2(hypotf), F2(fminf), F2(fmaxf), F2(copysignf), F2(remainderf),
    { "lrint", (uintptr_t)static_cast<long (*)(double)>(&::lrint) },
    { "lrintf", (uintptr_t)static_cast<long (*)(float)>(&::lrintf) },
    { "llrint", (uintptr_t)static_cast<long long (*)(double)>(&::llrint) },
    { "llrintf", (uintptr_t)static_cast<long long (*)(float)>(&::llrintf) },
    { "lround", (uintptr_t)static_cast<long (*)(double)>(&::lround) },
    { "lroundf", (uintptr_t)static_cast<long (*)(float)>(&::lroundf) },
    { "llround", (uintptr_t)static_cast<long long (*)(double)>(&::llround) },
    { "modf", (uintptr_t)static_cast<double (*)(double, double *)>(&::modf) },
    { "modff", (uintptr_t)static_cast<float (*)(float, float *)>(&::modff) },
    { "frexp", (uintptr_t)static_cast<double (*)(double, int *)>(&::frexp) },
    { "frexpf", (uintptr_t)static_cast<float (*)(float, int *)>(&::frexpf) },
    { "ldexp", (uintptr_t)static_cast<double (*)(double, int)>(&::ldexp) },
    { "ldexpf", (uintptr_t)static_cast<float (*)(float, int)>(&::ldexpf) },
    { "scalbn", (uintptr_t)static_cast<double (*)(double, int)>(&::scalbn) },
    { "scalbnf", (uintptr_t)static_cast<float (*)(float, int)>(&::scalbnf) },
    { "fma", (uintptr_t)static_cast<double (*)(double, double, double)>(&::fma) },
    { "fmaf", (uintptr_t)static_cast<float (*)(float, float, float)>(&::fmaf) },
    { "sincos", (uintptr_t)static_cast<void (*)(double, double *, double *)>(&::sincos) },
    { "sincosf", (uintptr_t)static_cast<void (*)(float, float *, float *)>(&::sincosf) },
    { NULL, 0 }
};
