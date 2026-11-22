#include "sysconf_compat.h"
#include <cstdio>
int main() {
    const int android_ids[] = {0x6,0x27,0x60,0x61,0x62,0x63};
    const int linux_ids[] = {_SC_CLK_TCK,_SC_PAGESIZE,_SC_NPROCESSORS_CONF,_SC_NPROCESSORS_ONLN,_SC_PHYS_PAGES,_SC_AVPHYS_PAGES};
    for (unsigned i=0;i<6;++i) {
        long actual=hd_android_sysconf(android_ids[i]);
        long expected=sysconf(linux_ids[i]);
        // Available memory changes between calls; validate that it is within physical RAM.
        if (i==5) { if (actual<0 || actual>sysconf(_SC_PHYS_PAGES)) return 1; }
        else if (actual!=expected) return 1;
        std::printf("Android 0x%x -> %ld\n",android_ids[i],actual);
    }
    errno=0;
    if (hd_android_sysconf(-1)!=-1 || errno!=EINVAL) return 2;
    std::puts("PASS: host mapping and unsupported selector");
}
