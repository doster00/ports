from pathlib import Path
root=Path(__file__).resolve().parent
source=Path('/mnt/d/Projetos/ports/hades-port/src/libc_extra.cpp').read_text()
assert source.count('DynLibFunction symtable_hd_libc[] = {')==1
assert '#include "hd.h"' in source
source=source.replace('#include "hd.h"','#include "hd.h"\n#include "sysconf_compat.h"')
source=source.replace('DynLibFunction symtable_hd_libc[] = {','DynLibFunction symtable_hd_libc[] = {\n    { "sysconf", (uintptr_t)&hd_android_sysconf },')
(root/'libc_extra.cpp').write_text(source)
print('Prepared corrected source; original project and installed loader unchanged.')
