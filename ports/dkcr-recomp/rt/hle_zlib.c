// The game's zlib (1.2.x, statically linked) replaced by the host's: same format, native speed.
// fn_80424d60 is an uncompress(): inflateInit_(strm, "1.2.x", 56), loop on inflate until Z_STREAM_END,
// store the output size, inflateEnd, return 1. (The original loops forever on corrupt input.)
#include "hle.h"
#include <zlib.h>

#include <stdio.h>
#include <stdlib.h>

void fn_80428320(CPU *c);   // inflateInit_(strm, version, stream_size)   (translated guest zlib)
void fn_804284b0(CPU *c);   // inflate(strm, flush)
void fn_80429c60(CPU *c);   // inflateEnd(strm)

// ZLIB_COMPARE=1: also run the game's translated inflate on the same input and compare with the host's.
// A difference means a translation bug inside zlib's code path (the input is the same for both).
static void compare_with_guest(CPU *c, u32 src, u32 srclen, u32 dst, u32 room, const u8 *ref, u32 reflen)
{
    static int runs;
    if (runs++ >= 20) return;
    u32 sp = c->r[1], lr = c->lr, r3 = c->r[3];
    c->r[1] = sp - 128;
    u32 strm = c->r[1] + 8;
    memset(MA(strm), 0, 56);
    wr32(strm + 0, src); wr32(strm + 4, srclen);
    wr32(strm + 12, dst); wr32(strm + 16, room);
    wr32(strm + 32, 0x80424D20u); wr32(strm + 36, 0x80424D40u);      // the game's zalloc / zfree
    c->r[3] = strm; c->r[4] = 0x80557757u; c->r[5] = 56; fn_80428320(c);
    s32 init = (s32)c->r[3], r = 0; int calls = 0;
    while (init == 0 && calls < 100000) {
        c->r[3] = strm; c->r[4] = 0; fn_804284b0(c); r = (s32)c->r[3]; calls++;
        if (r != 0) break;
    }
    u32 gin = rd32(strm + 8), gout = rd32(strm + 20);
    u32 n = gout < reflen ? gout : reflen, diff = n;
    for (u32 i = 0; i < n; i++) if (*MA(dst + i) != ref[i]) { diff = i; break; }
    hle_log("zlib compare #%d: %u -> %u bytes; guest inflateInit %d, inflate %d after %d calls, in %u out %u; first difference at %d%s",
            runs, srclen, reflen, init, r, calls, gin, gout, diff == n && gout == reflen ? -1 : (int)diff,
            diff == n && gout == reflen && r == 1 ? " (identical)" : "");
    c->r[3] = strm; fn_80429c60(c);
    c->r[1] = sp; c->lr = lr; c->r[3] = r3;
}

HLE(80424d60) /* BOOL uncompress(const void *src, u32 srcLen, void *dst, u32 *dstLen) */
{
    u32 src = ARG(0), srclen = ARG(1), dst = ARG(2), plen = ARG(3);
    uLongf outlen = rd32(plen);
    static int compare = -1;
    if (compare < 0) compare = getenv("ZLIB_COMPARE") != NULL;
    if (compare) {
        u8 *ref = malloc(outlen ? outlen : 1);
        uLongf reflen = outlen;
        if (ref && uncompress(ref, &reflen, MA(src), srclen) == Z_OK)
            compare_with_guest(c, src, srclen, dst, (u32)outlen, ref, (u32)reflen);
        free(ref);
    }
    int r = uncompress(MA(dst), &outlen, MA(src), srclen);
    if (r != Z_OK) {
        const u8 *s = MA(src);
        hle_log("zlib: uncompress(src 0x%08x, %u bytes, dst 0x%08x, room %u) failed with %d; input starts %02x %02x %02x %02x %02x %02x %02x %02x (lr 0x%08x)",
                src, srclen, dst, rd32(plen), r, s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7], c->lr);
        RET(0);
    }
    wr32(plen, (u32)outlen);
    RET(1);
}
