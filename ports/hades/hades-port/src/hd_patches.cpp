// Speed-ups patched into the game's own iOS executable (Game.iOS.Netflix.arm64, Hades 1.7.4 / Release 96135)
// once libhades.so has loaded it, fed by the probe log (probe.cpp):
//   "image: %d MB, header at %p, ..."           -> where the image is
//   "hades: initializers done ..., entering main" -> the image is final (fixed up, protected): patch it now
//
// FMOD sync points (14/11/2026): while the launch screen loads, the voice bank's ~8000 subsounds each get a
// sync point. FMOD keeps them in one sorted linked list per sound, and both addSyncPoint (insert in order)
// and getSyncPoint(index) (walk to the index-th point of a subsound) walk it from the head, so the load
// is quadratic: 80+ s on the RG52's A53 cores, with the list far bigger than the caches.
//  - addSyncPoint (img+0x101024), insert loop at +0x1011e4: when the tail's position is <= the new one, the
//    walk would end at the tail anyway -> append straight away.
//  - getSyncPoint (img+0x100e5c), walk at +0x100ebc: count is the number of points that pass the subsound
//    filter (getNumSyncPoints uses the same test), so the index-th from the head is the (count-index)-th
//    from the tail -> walk backwards. If the walk runs out (count disagrees) -> the original forward walk.
// Each patch first checks the instruction it replaces, so another build of the game is left alone.
// HD_NOPATCH=1 disables them.
#include "hd.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

extern "C" {
uintptr_t hdp_ret[4];   // filled in at patch time: absolute addresses to go back to in the image
void hdp_add_cave(void);
void hdp_get_cave(void);
}

asm(R"(
.text
.p2align 3
.global hdp_add_cave
.type hdp_add_cave, %function
hdp_add_cave:
    ldp  x9, x8, [x19, #240]      // replaced instruction: x9 = head sentinel, x8 = tail sentinel
    ldr  x10, [x8, #8]            // last node
    cmp  x10, x9
    b.eq 1f                       // empty list: original path
    ldr  w10, [x10, #24]          // its position
    cmp  w10, w22
    b.hi 1f                       // last > new: the walk is needed
    adrp x16, hdp_ret
    add  x16, x16, :lo12:hdp_ret
    ldr  x16, [x16, #0]           // img+0x101208: insert before the tail sentinel (x8)
    br   x16
1:  adrp x16, hdp_ret
    add  x16, x16, :lo12:hdp_ret
    ldr  x16, [x16, #8]           // img+0x1011e8: the original walk
    br   x16

.p2align 3
.global hdp_get_cave
.type hdp_get_cave, %function
hdp_get_cave:
    sub  w10, w8, w20             // w8 = count, w20 = index: want the (count-index)-th match from the tail
    ldp  x8, x9, [x21, #240]      // x8 = head sentinel, x9 = tail sentinel
    ldr  x11, [x21, #168]         // non-zero: only points of subsound [x21+192] count
    ldr  w13, [x21, #192]
    mov  x12, x9
2:  ldr  x12, [x12, #8]           // previous node
    cmp  x12, x8
    b.eq 4f                       // ran out: let the original code do it
    cbz  x11, 3f
    ldrh w14, [x12, #48]
    cmp  w13, w14
    b.ne 2b
3:  subs w10, w10, #1
    b.ne 2b
    mov  x8, x12
    adrp x16, hdp_ret
    add  x16, x16, :lo12:hdp_ret
    ldr  x16, [x16, #16]          // img+0x100f10: found, x8 = the point
    br   x16
4:  ldp  x8, x9, [x21, #240]      // the replaced instruction
    adrp x16, hdp_ret
    add  x16, x16, :lo12:hdp_ret
    ldr  x16, [x16, #24]          // img+0x100ec0
    br   x16
)");

static uintptr_t g_img;
uintptr_t hd_game_img(void) { return g_img; }

// a page within branch reach (+-128 MB) of the image for the trampolines (ldr x16, #8; br x16; .quad target)
static uint32_t *near_page(uintptr_t img)
{
    long pg = sysconf(_SC_PAGESIZE);
    for (long d = 1; d < 64; d++) {
        for (int s = -1; s <= 1; s += 2) {
            uintptr_t want = img + s * d * 0x100000;
            void *p = mmap((void *)want, pg, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
            if (p == MAP_FAILED) continue;
            if ((uintptr_t)p == want) return (uint32_t *)p;
            munmap(p, pg);
        }
    }
    return nullptr;
}

// current protection of the page holding addr, from /proc/self/maps (-1: unknown)
static int page_prot(uintptr_t addr)
{
    FILE *f = fopen("/proc/self/maps", "r");
    if (!f) return -1;
    char line[512]; int prot = -1;
    while (fgets(line, sizeof line, f)) {
        unsigned long lo, hi; char perms[8];
        if (sscanf(line, "%lx-%lx %7s", &lo, &hi, perms) != 3) continue;
        if (addr >= lo && addr < hi) {
            prot = (perms[0] == 'r' ? PROT_READ : 0) | (perms[1] == 'w' ? PROT_WRITE : 0) | (perms[2] == 'x' ? PROT_EXEC : 0);
            break;
        }
    }
    fclose(f);
    return prot;
}

static bool write_branch(uintptr_t site, uint32_t expect, uintptr_t target)
{
    uint32_t *p = (uint32_t *)site;
    if (*p != expect) { HD_LOG("patch: img+0x%lx is 0x%08x, not 0x%08x - left alone", (unsigned long)(site - g_img), *p, expect); return false; }
    long off = (long)target - (long)site;
    if (off < -(1L << 27) || off >= (1L << 27)) { HD_LOG("patch: img+0x%lx: trampoline out of reach", (unsigned long)(site - g_img)); return false; }
    long pg = sysconf(_SC_PAGESIZE);
    uintptr_t lo = site & ~(uintptr_t)(pg - 1);
    int prot = page_prot(site);
    if (prot < 0) prot = PROT_READ | PROT_EXEC;
    if (mprotect((void *)lo, pg, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) { HD_LOG("patch: mprotect failed"); return false; }
    *p = 0x14000000u | (uint32_t)((off >> 2) & 0x3ffffff);
    __builtin___clear_cache((char *)p, (char *)(p + 1));
    mprotect((void *)lo, pg, prot);
    return true;
}

static void apply(void)
{
    const char *e = getenv("HD_NOPATCH");
    if (e && *e && strcmp(e, "0")) { HD_LOG("patch: off (HD_NOPATCH)"); return; }
    uint32_t *t = near_page(g_img);
    if (!t) { HD_LOG("patch: no page near the image"); return; }
    struct { uintptr_t site; uint32_t expect; void (*cave)(void); } P[] = {
        { 0x1011e4, 0xa94f2269, hdp_add_cave },   // ldp x9, x8, [x19, #240]
        { 0x100ebc, 0xa94f26a8, hdp_get_cave },   // ldp x8, x9, [x21, #240]
    };
    hdp_ret[0] = g_img + 0x101208;
    hdp_ret[1] = g_img + 0x1011e8;
    hdp_ret[2] = g_img + 0x100f10;
    hdp_ret[3] = g_img + 0x100ec0;
    int done = 0;
    for (size_t i = 0; i < sizeof P / sizeof P[0]; i++) {
        uint32_t *tr = t + i * 4;
        tr[0] = 0x58000050;   // ldr x16, #8
        tr[1] = 0xD61F0200;   // br  x16
        *(uint64_t *)(tr + 2) = (uint64_t)(uintptr_t)P[i].cave;
    }
    __builtin___clear_cache((char *)t, (char *)(t + 16));
    mprotect(t, sysconf(_SC_PAGESIZE), PROT_READ | PROT_EXEC);
    for (size_t i = 0; i < sizeof P / sizeof P[0]; i++)
        if (write_branch(g_img + P[i].site, P[i].expect, (uintptr_t)(t + i * 4))) done++;
    HD_LOG("patch: FMOD sync points: %d of 2 applied (image %p)", done, (void *)g_img);
}

void hd_patches_on_probe(const char *msg)
{
    const char *h = strstr(msg, "header at ");
    if (!g_img && !strncmp(msg, "image: ", 7) && h) { g_img = (uintptr_t)strtoull(h + 10, nullptr, 16); return; }
    if (g_img && !strncmp(msg, "hades: initializers done", 24)) apply();
}
