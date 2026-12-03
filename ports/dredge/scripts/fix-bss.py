import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
old = """        if (p->p_memsz > p->p_filesz) {
            if (file_end & (PAGE_SZ - 1)) memset((void *)file_end, 0, file_page_end - file_end);
            if (seg_end > file_page_end) {
                void *r = mmap((void *)file_page_end, seg_end - file_page_end, PROT_READ | PROT_WRITE,
                               MAP_PRIVATE | MAP_FIXED | MAP_ANONYMOUS, -1, 0);
                if (r == MAP_FAILED) { set_err("%s: map bss: %s", m->path, strerror(errno)); return -1; }
            }
        } else if (!p->p_filesz) {
            /* nothing */
        }"""
new = """        if (p->p_memsz > p->p_filesz) {
            /* a segment with no file bytes (lld's own .bss PT_LOAD, filesz 0): its first page is
             * mapped only when an earlier segment shares it; otherwise it is still the PROT_NONE
             * reservation and gets fresh anonymous pages, as Android's linker does (dredge fix) */
            uintptr_t anon_from = file_page_end;
            if (!p->p_filesz && seg_page >= mapped_end) anon_from = seg_page;
            if ((file_end & (PAGE_SZ - 1)) && file_end < anon_from)
                memset((void *)file_end, 0, file_page_end - file_end);
            if (seg_end > anon_from) {
                void *r = mmap((void *)anon_from, seg_end - anon_from, PROT_READ | PROT_WRITE,
                               MAP_PRIVATE | MAP_FIXED | MAP_ANONYMOUS, -1, 0);
                if (r == MAP_FAILED) { set_err("%s: map bss: %s", m->path, strerror(errno)); return -1; }
            }
        }
        if (seg_end > mapped_end) mapped_end = seg_end;"""
assert s.count(old) == 1, 'trecho nao encontrado'
s = s.replace(old, new)
old2 = """    for (int i = 0; i < eh->e_phnum; i++) {
        const ElfW(Phdr) *p = &ph[i];
        if (p->p_type != PT_LOAD || p->p_memsz == 0) continue;
        uintptr_t seg = m->bias + p->p_vaddr;"""
assert s.count(old2) == 1, 'laco nao encontrado'
s = s.replace(old2, "    uintptr_t mapped_end = 0;   /* end of the pages mapped so far (segments are in address order) */\n" + old2)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('ok')
