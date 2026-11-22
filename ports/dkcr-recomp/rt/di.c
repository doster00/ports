// /dev/di: the disc drive, as IOS presents it to the game. The game partition is rebuilt on the fly
// from an extracted disc (DolphinTool extract: DATA/sys + DATA/files): its first bytes are boot.bin,
// bi2.bin and the apploader, then main.dol and fst.bin where boot.bin says, then every file at the
// offset the FST gives it. Reads outside any of them return zeros.
// Commands (in[0] >> 24) and their answers follow the IOS DI interface; 1 = success, 2 = error.
#include "hle.h"
#include <stdio.h>
#include <stdlib.h>

typedef struct { u64 off; u32 size; char *path; } region;
static region *g_reg; static int g_nreg, g_capreg;
static char g_root[1024];
static u8 g_id[32];
static int g_partition_open;
static void build_raw_area(const char *root);

static void add_region(u64 off, u32 size, const char *path)
{
    if (g_nreg == g_capreg) { g_capreg = g_capreg ? g_capreg * 2 : 512; g_reg = realloc(g_reg, (size_t)g_capreg * sizeof *g_reg); }
    g_reg[g_nreg++] = (region){off, size, strdup(path)};
}
static int by_off(const void *a, const void *b)
{
    const region *x = a, *y = b;
    return x->off < y->off ? -1 : x->off > y->off;
}
static long fsize(const char *p) { FILE *f = fopen(p, "rb"); if (!f) return -1; fseek(f, 0, SEEK_END); long n = ftell(f); fclose(f); return n; }
static u32 be32(const u8 *p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }

// root: the partition folder of an extracted disc (the one with sys/ and files/)
int di_init(const char *root)
{
    char p[1200];
    snprintf(g_root, sizeof g_root, "%s", root);
    snprintf(p, sizeof p, "%s/sys/boot.bin", root);
    FILE *f = fopen(p, "rb");
    if (!f) { perror(p); return -1; }
    u8 boot[0x440];
    if (fread(boot, 1, sizeof boot, f) != sizeof boot) { fclose(f); return -1; }
    fclose(f);
    memcpy(g_id, boot, 32);
    u64 dol = (u64)be32(boot + 0x420) << 2, fst = (u64)be32(boot + 0x424) << 2;
    add_region(0, 0x440, (snprintf(p, sizeof p, "%s/sys/boot.bin", root), p));
    add_region(0x440, 0x2000, (snprintf(p, sizeof p, "%s/sys/bi2.bin", root), p));
    snprintf(p, sizeof p, "%s/sys/apploader.img", root); add_region(0x2440, (u32)fsize(p), p);
    snprintf(p, sizeof p, "%s/sys/main.dol", root); add_region(dol, (u32)fsize(p), p);
    snprintf(p, sizeof p, "%s/sys/fst.bin", root);
    long fn = fsize(p);
    add_region(fst, (u32)fn, p);
    u8 *t = malloc((size_t)fn);
    f = fopen(p, "rb");
    if (!t || !f || fread(t, 1, (size_t)fn, f) != (size_t)fn) { if (f) fclose(f); free(t); return -1; }
    fclose(f);
    // FST: 12-byte entries (type<<24 | name offset, offset or parent, size or next), then the names
    u32 count = be32(t + 8);
    const char *names = (const char *)t + count * 12;
    char path[1024];
    u32 stack_end[64]; char *stack_pos[64]; int depth = 0;
    char *pos = path + snprintf(path, sizeof path, "%s/files", root);
    for (u32 i = 1; i < count; i++) {
        while (depth && i >= stack_end[depth - 1]) pos = stack_pos[--depth];
        const u8 *e = t + i * 12;
        const char *nm = names + (be32(e) & 0xFFFFFF);
        if (e[0] == 1) {
            stack_pos[depth] = pos; stack_end[depth++] = be32(e + 8);
            pos += snprintf(pos, (size_t)(path + sizeof path - pos), "/%s", nm);
        } else {
            snprintf(pos, (size_t)(path + sizeof path - pos), "/%s", nm);
            add_region((u64)be32(e + 4) << 2, be32(e + 8), path);
        }
    }
    free(t);
    qsort(g_reg, (size_t)g_nreg, sizeof *g_reg, by_off);
    build_raw_area(root);
    hle_log("DI: disc %.6s from %s: %d pieces, main.dol at 0x%llx, FST at 0x%llx", (const char *)g_id, root, g_nreg,
            (unsigned long long)dol, (unsigned long long)fst);
    return 0;
}

// Drive errors (low 24 bits of RequestError: sense key, ASC, ASCQ), as a retail Wii drive reports them
enum { ERR_NONE = 0, ERR_INV_CMD = 0x052000, ERR_BLOCK_OOB = 0x052100 };
static u32 g_err;
// A single-layer Wii disc holds 0x118240000 bytes. Raw (unencrypted) reads are only allowed in the
// disc header area below 0x50000 and in the last 256 KB of the layer; anything else is refused.
// The SDK reads just past the end of the first layer to tell single- from dual-layer discs.
#define SL_SIZE 0x118240000ull
static u8 g_raw[0x50000];                 // disc header, partition table, region data

static int raw_read(u8 *dst, u64 off, u32 len)
{
    if (off + len <= sizeof g_raw) { memcpy(dst, g_raw + off, len); return 1; }
    if (off >= SL_SIZE - 0x40000 && off + len <= SL_SIZE) { memset(dst, 0, len); return 1; }
    g_err = ERR_BLOCK_OOB;
    return 0;
}

static void build_raw_area(const char *root)
{
    char p[1200];
    memset(g_raw, 0, sizeof g_raw);
    snprintf(p, sizeof p, "%s/disc/header.bin", root);
    FILE *f = fopen(p, "rb");
    if (f) { size_t n = fread(g_raw, 1, 0x100, f); (void)n; fclose(f); } else memcpy(g_raw, g_id, 32);
    // partition table: group 0 has one partition (the game data, type 0) at an arbitrary 0x0F800000
    u8 *t = g_raw + 0x40000;
    t[3] = 1;                                         // group 0: 1 entry
    t[4] = 0x00; t[5] = 0x01; t[6] = 0x00; t[7] = 0x08; // its table at 0x40020 >> 2
    t[0x20] = 0x03; t[0x21] = 0xE0; t[0x22] = 0x00; t[0x23] = 0x00;   // partition at 0x0F800000 >> 2
    snprintf(p, sizeof p, "%s/disc/region.bin", root);
    f = fopen(p, "rb");
    if (f) { size_t n = fread(g_raw + 0x4E000, 1, 0x20, f); (void)n; fclose(f); }
}

static void read_partition(u8 *dst, u64 off, u32 len)
{
    memset(dst, 0, len);
    for (int i = 0; i < g_nreg; i++) {
        region *r = &g_reg[i];
        if (r->off >= off + len) break;
        if (r->off + r->size <= off) continue;
        u64 from = off > r->off ? off : r->off;
        u64 to = off + len < r->off + r->size ? off + len : r->off + r->size;
        FILE *f = fopen(r->path, "rb");
        if (!f) { hle_note_once("DI: cannot open %s", r->path); continue; }
        fseek(f, (long)(from - r->off), SEEK_SET);
        size_t got = fread(dst + (from - off), 1, (size_t)(to - from), f);
        (void)got;
        fclose(f);
    }
}

s32 di_ioctl(u32 cmd, u32 in, u32 inlen, u32 out, u32 outlen)
{
    u32 a1 = inlen >= 8 ? rd32(in + 4) : 0, a2 = inlen >= 12 ? rd32(in + 8) : 0;
    switch (cmd) {
    case 0x12:  // Inquiry: drive revision and date
        if (out && outlen >= 8) { memset(MA(out), 0, outlen); wr32(out, 0x00000002u); wr32(out + 4, 0x20060526u); }
        return 1;
    case 0x70:  // ReadDiskID: the first 32 bytes of the disc
        if (out) memcpy(MA(out), g_id, outlen < 32 ? outlen : 32);
        return 1;
    case 0x71:  // Read from the open partition: length a1 bytes at offset a2 << 2
        read_partition(MA(out), (u64)a2 << 2, a1);
        return 1;
    case 0x7A:  // GetCoverStatus: 2 = disc inside, cover closed
        if (out && outlen >= 4) wr32(out, 2);
        return 1;
    case 0x7E: case 0x7F:   // ResetNotify / ...: accepted
        return 1;
    case 0x86:  // ClearCoverInterrupt
        return 1;
    case 0x88:  // GetCoverRegister (DICVR): bit 0 = cover open
        if (out && outlen >= 4) wr32(out, 0);
        return 1;
    case 0x8A:  // Reset (a1 = spin up)
        return 1;
    case 0x8C:  // ClosePartition
        g_partition_open = 0;
        return 1;
    case 0x8D:  // UnencryptedRead: a1 bytes of the raw disc at a2 << 2
        return raw_read(MA(out), (u64)a2 << 2, a1) ? 1 : 2;
    case 0x95:  // GetStatusRegister (DISR)
        if (out && outlen >= 4) wr32(out, 0);
        return 1;
    case 0xAB: case 0xE3: case 0xE4:   // Seek / SetMaximumRotation / ...: accepted
        return 1;
    // 0xA4 ReportKey (DVD-video key exchange) is refused by a retail Wii drive: the SDK checks for that
    case 0xE0:  // RequestError: drive status in the top byte (0 = ready), the last error below; reading clears it
        if (out && outlen >= 4) wr32(out, g_err);
        g_err = ERR_NONE;
        return 1;
    }
    // a command a retail drive does not take (debug/report commands, DVD-video...): refused
    hle_log("DI ioctl 0x%02x (args 0x%x 0x%x, out %u bytes): not supported -> invalid command", cmd, a1, a2, outlen);
    g_err = ERR_INV_CMD;
    return 2;
}

// vec: in vectors then out vectors, each {u32 address, u32 length}
s32 di_ioctlv(u32 cmd, u32 nin, u32 nout, u32 vec)
{
    if (cmd == 0x8B) {      // OpenPartition: out[0] = the partition's TMD, out[1] = ES error code
        u32 tmd = rd32(vec + 8 * nin), tmdlen = rd32(vec + 8 * nin + 4);
        char p[1200]; snprintf(p, sizeof p, "%s/tmd.bin", g_root);
        FILE *f = fopen(p, "rb");
        if (tmd && tmdlen) {
            memset(MA(tmd), 0, tmdlen);
            if (f) { size_t got = fread(MA(tmd), 1, tmdlen, f); (void)got; }
        }
        if (f) fclose(f);
        if (nout > 1) { u32 err = rd32(vec + 8 * (nin + 1)); if (err) wr32(err, 0); }
        g_partition_open = 1;
        hle_log("DI: partition opened (TMD %u bytes from tmd.bin)", tmdlen);
        return 1;
    }
    hle_log("DI ioctlv 0x%02x (%u in, %u out): not handled -> 1", cmd, nin, nout);
    return 1;
}
