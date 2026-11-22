// The state a Wii game finds in memory when its entry point runs: the "low memory" globals that the
// system menu, IOS and the apploader leave behind (disc id, memory sizes, clock speeds, IOS version)
// and the disc's file table (fst.bin) at the top of MEM1. Values as documented for a retail console
// (the same ones emulators write when they boot a disc directly).
#include "hle.h"
#include <stdio.h>
#include <stdlib.h>

u32 wii_scratch_addr;

static long read_file(const char *dir, const char *name, u32 guest_addr, long max)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return -1; }
    long n = (long)fread(MA(guest_addr), 1, (size_t)max, f);
    fclose(f);
    return n;
}

static long file_size(const char *dir, const char *name)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fclose(f);
    return n;
}

// sysdir: the folder with boot.bin, bi2.bin and fst.bin of the game partition (DATA/sys of an extracted disc)
int wii_boot_setup(const char *sysdir)
{
    if (read_file(sysdir, "boot.bin", 0x80000000u, 0x20) != 0x20) return -1;    // game id, disc number, 0x5D1C9EA3 at 0x18

    long fst_size = file_size(sysdir, "fst.bin");
    if (fst_size <= 0) return -1;
    u32 fst_addr = (0x817FEC60u - (u32)fst_size) & ~31u;
    u32 bi2_addr = (fst_addr - 0x2000u) & ~31u;
    if (read_file(sysdir, "fst.bin", fst_addr, fst_size) != fst_size) return -1;
    if (read_file(sysdir, "bi2.bin", bi2_addr, 0x2000) <= 0) return -1;
    // 0x1000 bytes below BI2 belong to the runtime (the scheduler's idle context lives there);
    // the game's arena ends below them
    wii_scratch_addr = bi2_addr - 0x1000u;
    memset(MA(wii_scratch_addr), 0, 0x1000);
    u32 arena_hi = wii_scratch_addr;

    wr32(0x80000020u, 0x0D15EA5Eu);     // boot magic
    wr32(0x80000024u, 1);               // version
    wr32(0x80000028u, 0x01800000u);     // MEM1 size (24 MB)
    wr32(0x8000002Cu, 0x00000023u);     // console type: retail
    wr32(0x80000030u, 0);               // arena low (OSInit fills it)
    wr32(0x80000034u, arena_hi);        // arena high: below the FST, BI2 and the runtime's scratch
    wr32(0x80000038u, fst_addr);        // FST
    wr32(0x8000003Cu, (u32)fst_size);   // FST max size
    wr32(0x800000CCu, 0);               // video mode: NTSC
    wr32(0x800000F0u, 0x01800000u);     // simulated memory size
    wr32(0x800000F4u, bi2_addr);        // BI2
    wr32(0x800000F8u, 0x0E7BE2C0u);     // bus clock: 243 MHz
    wr32(0x800000FCu, 0x2B73A840u);     // CPU clock: 729 MHz

    wr32(0x800030C0u, 0); wr32(0x800030C4u, 0);     // EXI probe start times
    wr32(0x800030D8u, 0xFFFFFFFFu);
    wr32(0x800030DCu, 0);
    wr16(0x800030E6u, 0x8201);          // boot program version
    wr32(0x800030F0u, 0);               // apploader parameters
    wr32(0x80003100u, 0x01800000u);     // physical MEM1 size
    wr32(0x80003104u, 0x01800000u);     // simulated MEM1 size
    wr32(0x80003108u, 0x81800000u);     // end of MEM1
    wr32(0x8000310Cu, 0);               // MEM1 arena start (OSInit)
    wr32(0x80003110u, arena_hi);        // MEM1 arena end
    wr32(0x80003118u, 0x04000000u);     // physical MEM2 size (64 MB)
    wr32(0x8000311Cu, 0x04000000u);     // simulated MEM2 size
    wr32(0x80003120u, 0x93600000u);     // end of MEM2 addressable by the game
    wr32(0x80003124u, 0x90000800u);     // usable MEM2 start
    wr32(0x80003128u, 0x933E0000u);     // usable MEM2 end
    wr32(0x80003130u, 0x933E0000u);     // IOS IPC buffer start
    wr32(0x80003134u, 0x93400000u);     // IOS IPC buffer end
    wr32(0x80003138u, 0x00000011u);     // Hollywood revision
    wr32(0x80003140u, 0x003A1920u);     // IOS version (IOS58 v6432); refined when the title's TMD is read
    wr32(0x80003144u, 0x00062507u);     // IOS build date
    wr32(0x80003158u, 0x0000FF16u);     // DDR vendor code
    wr32(0x8000315Cu, 0x80010101u);     // boot program / apploader versions
    wr32(0x80003160u, 0);
    memcpy(MA(0x80003180u), MA(0x80000000u), 4);    // game code
    wr32(0x80003184u, 0x80000000u);     // title type: disc
    wr32(0x80003188u, 0x003A1920u);     // IOS version the title expects
    hle_log("boot environment ready: %.6s, FST at 0x%08x (%ld bytes), BI2 at 0x%08x", (const char *)MA(0x80000000u), fst_addr, fst_size, bi2_addr);
    return 0;
}
