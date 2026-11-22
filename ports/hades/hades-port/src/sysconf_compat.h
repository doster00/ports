#pragma once
#include <cerrno>
#include <unistd.h>

// Android bionic values from libc/include/bits/sysconf.h.
// Unknown selectors fail explicitly instead of reaching glibc with a different meaning.
static long hd_android_sysconf(int selector) {
    switch (selector) {
    case 0x0006: return sysconf(_SC_CLK_TCK);
    case 0x0027: return sysconf(_SC_PAGESIZE);
    case 0x0060: return sysconf(_SC_NPROCESSORS_CONF);
    case 0x0061: return sysconf(_SC_NPROCESSORS_ONLN);
    case 0x0062: return sysconf(_SC_PHYS_PAGES);
    case 0x0063: return sysconf(_SC_AVPHYS_PAGES);
    default: errno = EINVAL; return -1;
    }
}
