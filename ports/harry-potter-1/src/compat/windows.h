// O pouco de Win32 que sobrou no runtime do XBERecomp depois dos remendos (patch_runtime.py), em POSIX.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <ctime>
#include <string>
#include <unistd.h>
typedef uint32_t DWORD;
typedef void* HANDLE;
struct SYSTEMTIME { uint16_t wYear, wMonth, wDay, wHour, wMinute, wSecond; };
inline void GetLocalTime(SYSTEMTIME* s) {
    time_t t = time(nullptr); tm r{}; localtime_r(&t, &r);
    *s = {uint16_t(r.tm_year + 1900), uint16_t(r.tm_mon + 1), uint16_t(r.tm_mday), uint16_t(r.tm_hour), uint16_t(r.tm_min), uint16_t(r.tm_sec)};
}
inline void Sleep(uint32_t ms) { usleep(ms * 1000); }
#define MB_ICONERROR 0
#define MB_TOPMOST 0
#define MB_OK 0
inline int MessageBoxW(void*, const wchar_t* text, const wchar_t*, int) { fprintf(stderr, "%ls\n", text); return 0; }
