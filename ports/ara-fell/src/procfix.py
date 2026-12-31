# Corrige os std::ifstream/ofstream da libstdc++ embutida na libunity de 32 bits (gnustl, Unity ate 2019.2):
# std::__basic_file<char> le FILE::_file da bionic (short em +14) direto; na glibc o descritor e' _fileno, em +56.
# Sem isto toda leitura vai para o descritor 0: SystemInfo mostra 0 nucleos e 0 MB, a fila de tarefas fica sem
# trabalhadores e cada JobGroup vaza. uso: procfix.py <unityhooks.c>
import sys
p = sys.argv[1]; s = open(p, encoding='utf-8').read()
if 'bionic_file_on_load' in s: sys.exit('ja aplicado')
novo = r'''
// --- bionic's FILE inside libunity (32-bit): the NDK's libstdc++ (gnustl) reads the descriptor with bionic's fileno()
// macro, a short at FILE + 14; glibc keeps it at + 56 (_fileno). Unread, every std::ifstream of the player reads
// descriptor 0 instead of its file (/proc/cpuinfo, /proc/meminfo: 0 cores, 0 MB, no job workers). The loads in
// std::__basic_file<char> get the other offset (same instruction, ldrsh.w). UA_BIONIC_FILE=0 leaves them.
static void bionic_file_on_load(uintptr_t base, size_t size)
{
#if defined(__arm__)
    static const uint8_t xsgetn[] = { 0xf8, 0xb5, 0x07, 0x46, 0x0e, 0x46, 0x15, 0x46, 0x3b, 0x68, 0x31, 0x46, 0x2a, 0x46, 0xb3, 0xf9, 0x0e, 0x00 };
    const char *v = getenv("UA_BIONIC_FILE");
    if (v && !strcmp(v, "0")) return;
    const uint8_t *f = memmem((const void *)base, size, xsgetn, sizeof xsgetn);
    if (!f) return;
    int n = 0;
    for (uintptr_t a = (uintptr_t)f; a < (uintptr_t)f + 0x164; a += 2) {      // xsgetn ... showmanyc
        const uint8_t *q = (const uint8_t *)a;
        if ((q[0] & 0xf0) == 0xb0 && q[1] == 0xf9 && q[2] == 0x0e && !(q[3] & 0x0f)) {
            uint8_t w[4] = { q[0], q[1], 0x38, q[3] };
            if (patch_bytes(a, w, 4) == 0) n++;
        }
    }
    fprintf(stderr, "[unityhooks] libstdc++ file streams: %d descriptor loads moved to glibc's FILE (+0x%x)\n", n, (unsigned)((uintptr_t)f - base));
#else
    (void)base; (void)size;
#endif
}

void unityhooks_on_load(so_module *m)
'''
s = s.replace('\nvoid unityhooks_on_load(so_module *m)\n', novo, 1)
a = '    enginerw_on_load_match(base, size); '
assert a in s
s = s.replace(a, '    bionic_file_on_load(base, size);            // UA_BIONIC_FILE\n' + a, 1)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
