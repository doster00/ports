// incluido a forca (-include): funcoes da MSVC que o runtime chama sem <windows.h>
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
inline FILE* _wfopen(const char* p, const wchar_t* m) { std::string s; for (; *m; m++) s += char(*m); return std::fopen(p, s.c_str()); }
inline const wchar_t* _wgetenv(const wchar_t*) { return nullptr; }
#define _fseeki64 fseeko
