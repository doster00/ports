import os
p = os.path.expanduser('~/bo3/takedawn/src/game/recomp/gen/recomp_0000.c')
s = open(p, encoding='utf-8').read()
a = '_fa = RECOMP_PATCH_U32("graphics.crash_60fps", "1", 0x0u, _fa) & 0xFFu; _fas = (int32_t)(int8_t)(_fa); /* patch 0x0001A17A */'
b = 'loc_0001A18B: ;\n    MEM32(0x4D5390) = ebx;\n    MEM8(0x4D538D) = 1;'
assert s.count(a) == 1 and s.count(b) == 1, 'padrao'
helper = '''
/* apkport/RG52 (BO3_RACE_30FPS=1): one-player stages always ask for the title's
 * own half rate (30 Hz flips, 2..8 steps), stepping by the clock (mode 1).
 * Only this compare sees the crash-camera byte as set; the byte is untouched. */
extern char *getenv(const char *);
static int bo3_race30(void)
{
    static int v = -1;
    if (v < 0) { const char *e = getenv("BO3_RACE_30FPS"); v = (e && e[0] == '1') ? 1 : 0; }
    return v;
}
'''
i = s.index('void sub_0001A130(void)')
s = s[:i] + helper.lstrip() + '\n' + s[i:]
s = s.replace(a, a + '\n    if (bo3_race30()) { _fa = 1; _fas = 1; } /* apkport: race at 30 */')
s = s.replace(b, 'loc_0001A18B: ;\n    MEM32(0x4D5390) = bo3_race30() ? 1u : ebx; /* apkport: clock steps */\n    MEM8(0x4D538D) = 1;')
open(p, 'w', encoding='utf-8').write(s)
print('ok')
