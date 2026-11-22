// libhades.so's own diagnostic log, probe_log(fmt, ...), is compiled to an empty function in the
// release build ("uikit: entering the run loop", "vk: window %s", missing Objective-C methods...).
// Its first 16 bytes become an absolute jump to hd_probe_log, which prints the message once it has
// been seen fewer than 40 times (it is also called per frame). HD_PROBE=0 leaves it empty.
#include "hd.h"
#include <stdarg.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <mutex>
#include <unordered_map>

static std::mutex g_probe_mu;
static std::unordered_map<const void *, int> g_probe_seen;
static int g_probe_lines;

void hd_patches_on_probe(const char *msg);   // hd_patches.cpp

extern "C" void hd_probe_log(const char *fmt, ...)
{
    // the two messages hd_patches.cpp waits for come once each, early: always format those
    bool patch_msg = !strncmp(fmt, "image: ", 7) || !strncmp(fmt, "hades: initializers done", 24);
    if (!patch_msg) {
        std::lock_guard<std::mutex> lk(g_probe_mu);
        int &n = g_probe_seen[fmt];
        if (++n > 40 || ++g_probe_lines > 50000) return;
    }
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (patch_msg) hd_patches_on_probe(buf);
    fprintf(HD_OUT, "[probe t%ld] %s\n", (long)syscall(SYS_gettid), buf);
}

bool hd_probe_install(so_module *mod)
{
    const char *e = getenv("HD_PROBE");
    if (e && !strcmp(e, "0")) return false;
    uint8_t *f = (uint8_t *)so_symbol(mod, "probe_log");
    if (!f) { HD_LOG("probe: no probe_log in libhades.so"); return false; }
    // the empty build of probe_log: sub sp,sp,#0xc0 ... add sp,sp,#0xc0; ret (44 bytes). Only patch that.
    if (*(uint32_t *)f != 0xD10303FF) { HD_LOG("probe: probe_log at %p is not the empty one (0x%08x), left as is", f, *(uint32_t *)f); return false; }
    long pg = sysconf(_SC_PAGESIZE);
    uintptr_t lo = (uintptr_t)f & ~(uintptr_t)(pg - 1), hi = ((uintptr_t)f + 16 + pg - 1) & ~(uintptr_t)(pg - 1);
    if (mprotect((void *)lo, hi - lo, PROT_READ | PROT_WRITE | PROT_EXEC) != 0) { HD_LOG("probe: mprotect failed"); return false; }
    uint32_t *c = (uint32_t *)f;
    c[0] = 0x58000050;   // ldr x16, #8
    c[1] = 0xD61F0200;   // br  x16
    *(uint64_t *)(f + 8) = (uint64_t)(uintptr_t)&hd_probe_log;
    __builtin___clear_cache((char *)f, (char *)f + 16);
    mprotect((void *)lo, hi - lo, PROT_READ | PROT_EXEC);
    HD_LOG("probe: libhades.so's probe_log (%p) now logs", f);
    return true;
}
