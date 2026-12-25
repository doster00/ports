/* Kynseed port helpers: fast PNG decoder and Windows-style path lookup (LD_PRELOAD). */
#define _GNU_SOURCE
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdint.h>
#include <stdarg.h>
#include <errno.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <dirent.h>
#include <unistd.h>
#include <limits.h>
#include <sys/stat.h>
#include "libdeflate.h"
#ifdef __aarch64__
__asm__(".symver dlsym,dlsym@GLIBC_2.17"); /* also loads on systems older than glibc 2.34 */
#endif

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static inline int paeth(int a, int b, int c) {
    int p = b - c, q = a - c, pa = abs(p), pb = abs(q), pc = abs(p + q);
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}
static void unfilter(int f, uint8_t *r, const uint8_t *u, int n, int bpp) {
    int i;
    switch (f) {
    case 1: for (i = bpp; i < n; i++) r[i] += r[i - bpp]; break;
    case 2: if (u) for (i = 0; i < n; i++) r[i] += u[i]; break;
    case 3: for (i = 0; i < bpp; i++) { r[i] += (u ? u[i] : 0) >> 1; }
            for (; i < n; i++) { r[i] += (r[i - bpp] + (u ? u[i] : 0)) >> 1; }
            break;
    case 4: if (!u) { for (i = bpp; i < n; i++) r[i] += r[i - bpp]; break; }
            if (bpp == 4) {
                int a0 = 0, a1 = 0, a2 = 0, a3 = 0, c0 = 0, c1 = 0, c2 = 0, c3 = 0;
                for (i = 0; i < n; i += 4) {
                    a0 = r[i] = r[i] + paeth(a0, u[i], c0); c0 = u[i];
                    a1 = r[i+1] = r[i+1] + paeth(a1, u[i+1], c1); c1 = u[i+1];
                    a2 = r[i+2] = r[i+2] + paeth(a2, u[i+2], c2); c2 = u[i+2];
                    a3 = r[i+3] = r[i+3] + paeth(a3, u[i+3], c3); c3 = u[i+3];
                }
                break;
            }
            for (i = 0; i < bpp; i++) r[i] += u[i];
            for (; i < n; i++) r[i] += paeth(r[i - bpp], u[i], u[i - bpp]);
            break;
    }
}

/* 8-bit, non-interlaced, any colour type; returns RGBA with fully transparent pixels zeroed (XNA rule). NULL = let the caller fall back. */
__attribute__((visibility("default"))) uint8_t *kyn_png_load(const char *path, int *w, int *h) {
    FILE *f = fopen(path, "rb"); if (!f) return NULL;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = n > 57 ? malloc(n) : NULL, *out = NULL, *raw = NULL;
    if (!d || fread(d, 1, n, f) != (size_t)n) { fclose(f); free(d); return NULL; }
    fclose(f);
    static const uint8_t sig[8] = { 137, 80, 78, 71, 13, 10, 26, 10 };
    uint8_t pal[1024]; memset(pal, 255, sizeof pal); int haspal = 0, key = 0;
    if (memcmp(d, sig, 8)) goto end;
    int W = be32(d + 16), H = be32(d + 20), depth = d[24], ct = d[25], lace = d[28];
    int ch = ct == 6 ? 4 : ct == 2 ? 3 : ct == 4 ? 2 : (ct == 0 || ct == 3) ? 1 : 0;
    if (depth != 8 || lace || !ch || W <= 0 || H <= 0 || W > 16384 || H > 16384) goto end;
    size_t zn = 0; uint8_t *z = d; long p = 8; /* IDAT data is compacted in place */
    while (p + 12 <= n) {
        uint32_t len = be32(d + p); const uint8_t *t = d + p + 4;
        if (len > (uint32_t)n || p + 12 + (long)len > n) break;
        if (!memcmp(t, "IDAT", 4)) { memmove(z + zn, t + 4, len); zn += len; }
        else if (!memcmp(t, "PLTE", 4)) { for (uint32_t i = 0; i < len / 3 && i < 256; i++) memcpy(pal + i * 4, t + 4 + i * 3, 3); haspal = 1; }
        else if (!memcmp(t, "tRNS", 4)) { if (ct == 3) for (uint32_t i = 0; i < len && i < 256; i++) pal[i * 4 + 3] = t[4 + i]; else key = 1; }
        else if (!memcmp(t, "IEND", 4)) break;
        p += 12 + len;
    }
    if (key || (ct == 3 && !haspal)) goto end;
    size_t stride = (size_t)W * ch, rawn = (stride + 1) * H, outn = (size_t)W * H * 4;
    raw = malloc(rawn > outn ? rawn : outn); if (!raw) goto end;
    struct libdeflate_decompressor *dc = libdeflate_alloc_decompressor(); size_t got = 0;
    int rc = libdeflate_zlib_decompress(dc, z, zn, raw, rawn, &got); libdeflate_free_decompressor(dc);
    if (rc != LIBDEFLATE_SUCCESS || got != rawn) goto end;
    free(d); d = NULL;
    for (int y = 0; y < H; y++) { /* strip filter bytes moving forward in the same buffer */
        uint8_t *s = raw + y * (stride + 1), *o = raw + y * stride; int flt = *s;
        memmove(o, s + 1, stride); unfilter(flt, o, y ? o - stride : NULL, stride, ch);
    }
    size_t px = (size_t)W * H;
    if (ch == 4) out = raw;
    else {
        out = raw; /* expand backwards in place */
        for (size_t i = px; i-- > 0;) {
            const uint8_t *s = raw + i * ch; uint8_t v[4];
            if (ct == 2) { v[0] = s[0]; v[1] = s[1]; v[2] = s[2]; v[3] = 255; }
            else if (ct == 3) memcpy(v, pal + s[0] * 4, 4);
            else { v[0] = v[1] = v[2] = s[0]; v[3] = ct == 4 ? s[1] : 255; }
            memcpy(out + i * 4, v, 4);
        }
    }
    uint32_t *q = (uint32_t *)out;
    for (size_t i = 0; i < px; i++) q[i] = q[i] >> 24 ? q[i] : 0;
    raw = NULL; *w = W; *h = H;
end:
    free(d); free(raw); return out;
}
__attribute__((visibility("default"))) void kyn_free(void *p) { free(p); }

/* ---- path lookup: '\' as separator and case-insensitive names, only for relative paths or below KYN_ROOT ---- */
#define REAL(n) static __typeof__(n) *r_##n; if (!r_##n) r_##n = (__typeof__(n) *)dlsym(RTLD_NEXT, #n)
static int mine(const char *p) {
    static const char *root; static int init; if (!init) { root = getenv("KYN_ROOT"); init = 1; }
    if (!root || !p || !*p) return 0;
    return *p != '/' || !strncmp(p, root, strlen(root));
}
/* Rewrites the longest existing prefix; the rest is kept as given (files being created). */
static const char *fix(const char *in, char *out) {
    if (!mine(in) || strlen(in) >= PATH_MAX) return in;
    int e = errno; char tmp[PATH_MAX]; strcpy(tmp, in); for (char *c = tmp; *c; c++) if (*c == '\\') *c = '/';
    out[0] = 0; char *s = tmp; if (*s == '/') strcpy(out, "/");
    REAL(access); REAL(opendir);
    while (*s) {
        while (*s == '/') s++;
        if (!*s) break;
        char *t = strchr(s, '/'); size_t l = t ? (size_t)(t - s) : strlen(s), ol = strlen(out);
        if (ol && out[ol - 1] != '/') { strcat(out, "/"); ol++; }
        strncat(out, s, l);
        if (r_access(out, F_OK)) {
            char dir[PATH_MAX]; memcpy(dir, out, ol); dir[ol] = 0; DIR *d = r_opendir(ol ? dir : "."); struct dirent *de; int ok = 0;
            if (d) { while ((de = readdir(d))) if (strlen(de->d_name) == l && !strncasecmp(de->d_name, s, l)) { strcpy(out + ol, de->d_name); ok = 1; break; } closedir(d); }
            if (!ok) { s += l; if (*s) strcat(out, s); break; }
        }
        s += l;
    }
    errno = e; return out;
}
#define TRY(call_in, call_fixed, bad) \
    if (!mine(p) || (!strchr(p, '\\') )) { __typeof__(call_in) ret_ = call_in; if (ret_ != bad || errno != ENOENT || !mine(p)) return ret_; } \
    { char b[PATH_MAX]; const char *q = fix(p, b); return call_fixed; }
#define EXP __attribute__((visibility("default")))
EXP int open(const char *p, int fl, ...) { mode_t m = 0; va_list a; va_start(a, fl); if (fl & (O_CREAT | O_TMPFILE)) m = va_arg(a, mode_t); va_end(a);
    REAL(open); if ((fl & O_CREAT) && mine(p)) { char b[PATH_MAX]; return r_open(fix(p, b), fl, m); } TRY(r_open(p, fl, m), r_open(q, fl, m), -1) }
EXP int open64(const char *p, int fl, ...) { mode_t m = 0; va_list a; va_start(a, fl); if (fl & (O_CREAT | O_TMPFILE)) m = va_arg(a, mode_t); va_end(a);
    REAL(open64); if ((fl & O_CREAT) && mine(p)) { char b[PATH_MAX]; return r_open64(fix(p, b), fl, m); } TRY(r_open64(p, fl, m), r_open64(q, fl, m), -1) }
EXP int access(const char *p, int m) { REAL(access); TRY(r_access(p, m), r_access(q, m), -1) }
EXP DIR *opendir(const char *p) { REAL(opendir); TRY(r_opendir(p), r_opendir(q), NULL) }
EXP int mkdir(const char *p, mode_t m) { REAL(mkdir); char b[PATH_MAX]; return r_mkdir(fix(p, b), m); }
EXP int unlink(const char *p) { REAL(unlink); TRY(r_unlink(p), r_unlink(q), -1) }
EXP int rename(const char *o, const char *n) { REAL(rename); char a[PATH_MAX], b[PATH_MAX]; return r_rename(fix(o, a), fix(n, b)); }
#ifdef stat
#undef stat
#endif
EXP int stat(const char *p, struct stat *s) { static int (*r)(const char *, struct stat *); if (!r) r = dlsym(RTLD_NEXT, "stat");
    if (!r) { static int (*x)(int, const char *, struct stat *); if (!x) x = dlsym(RTLD_NEXT, "__xstat"); int v0 =
#ifdef __aarch64__
        0
#else
        1
#endif
        ; TRY(x(v0, p, s), x(v0, q, s), -1) }
    TRY(r(p, s), r(q, s), -1) }
EXP int stat64(const char *p, struct stat64 *s) { return stat(p, (struct stat *)s); }
EXP int __xstat(int v, const char *p, struct stat *s) { static int (*x)(int, const char *, struct stat *); if (!x) x = dlsym(RTLD_NEXT, "__xstat"); TRY(x(v, p, s), x(v, q, s), -1) }
EXP int __xstat64(int v, const char *p, struct stat64 *s) { return __xstat(v, p, (struct stat *)s); }

/* PortMaster's Mono for ARM exports 14 thousand LLVM symbols. Mesa's drivers need another LLVM, bind to Mono's and crash when the window is
   created. With KYN_DEEPBIND=1 (set by the launcher when the system's EGL is not libmali) the graphics libraries look in their own first. */
EXP void *dlopen(const char *p, int fl) {
    static void *(*r)(const char *, int); static int on = -1; if (!r) r = (void *(*)(const char *, int))dlsym(RTLD_NEXT, "dlopen");
    if (on < 0) { const char *e = getenv("KYN_DEEPBIND"); on = e && *e == '1'; }
    /* Not glvnd's front (libGL, libEGL, libGLX): isolated, it would call libc's dlopen directly and load the driver without this. */
    static const char *const gl[] = { "_mesa", "gbm.so", "_dri", "gallium", "libLLVM", "libEGL", "libGLES", "libgbm" };
    if (on && p && !(fl & RTLD_NOLOAD)) {
        static int nv = -1; if (nv < 0) { void *h = r("libGLdispatch.so.0", RTLD_LAZY); nv = h != NULL; }
        for (unsigned i = 0; i < (nv ? 5 : 8); i++) if (strstr(p, gl[i])) { fl |= RTLD_DEEPBIND; break; }
    }
    return r(p, fl);
}
