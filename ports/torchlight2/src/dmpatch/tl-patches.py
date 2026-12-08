#!/usr/bin/env python3
"""Patches do Torchlight II sobre o checkout do DroidPlay (idempotente). Uso: tl-patches.py <droidplay-core>

1. patch_nso.py: tabela de saltos com a base copiada antes da leitura (Torchlight II 1.0.5 main+0x19e0a6c):
     cmp w13,#0x8f; b.hi X; adrp x18,P; add x18,x18,#lo; mov x0,x18; ldrsw x18,[x18,x13,lsl #2]; add x18,x18,x0; br x18
   Nenhum detector existente aceita o ldrsw com base x18 e o add com a cópia. O novo detector só é tentado depois de
   todos os outros (antes do assert), então tabelas já reconhecidas em outros jogos não mudam.
"""
import sys, pathlib

root = pathlib.Path(sys.argv[1])
p = root / 'dm/tools/patch_nso.py'
s = p.read_text()

FUNC = '''def jump_base_copied(insl, j):
    """Torchlight II 1.0.5 main+0x19e0a6c (tl-patches.py): cmp wI,#N; b.hi; adrp x18,P; add x18,x18,#lo; mov xC,x18; ldrsw x18,[x18,xI,lsl #2]; add x18,x18,xC; br x18.
    The five instructions before the br must be exactly that, consecutive; the bounds check on wI is searched back within 16 instructions with nothing writing wI after it.
    Every target must be an instruction of the function. Tried after every other recognizer."""
    if j < 5: return None
    a, b, c, d, e = insl[j - 5:j]
    if any(y.address != x.address + 4 for x, y in zip(insl[j - 5:j], insl[j - 4:j + 1])): return None
    if a.mnemonic != 'adrp' or not a.op_str.startswith('x18,'): return None
    m = re.fullmatch(r'x18, x18, #(0x[0-9a-f]+|\\d+)', b.op_str) if b.mnemonic == 'add' else None
    if not m: return None
    lo = int(m.group(1), 0)
    mc = re.fullmatch(r'(x\\d+), x18', c.op_str) if c.mnemonic == 'mov' else None
    if not mc: return None
    cp = mc.group(1)
    md = re.fullmatch(r'x18, \\[x18, x(\\d+), lsl #2\\]', d.op_str) if d.mnemonic == 'ldrsw' else None
    if not md or e.mnemonic != 'add' or e.op_str != f'x18, x18, {cp}': return None
    wi = 'w' + md.group(1); xi = 'x' + md.group(1)
    if cp in (xi,): return None
    n = None
    for q in range(j - 6, max(-1, j - 22), -1):
        x = insl[q]
        if x.mnemonic == 'cmp' and re.fullmatch(rf'{wi}, #(0x[0-9a-f]+|\\d+)', x.op_str):
            # the b.hi may come a few stores later (main+0x19e0a48: cmp; strb; str; b.hi), with nothing setting the flags in between
            hi = [z for z in range(q + 1, j - 5) if insl[z].mnemonic == 'b.hi']
            if len(hi) != 1 or insl[j - 6].mnemonic != 'b.hi': return None
            if any(insl[z].mnemonic in ('cmp', 'cmn', 'tst') or insl[z].mnemonic.endswith('s') and insl[z].mnemonic not in ('ldrs', 'ldrsw', 'ldrsb', 'ldrsh')
                   for z in range(q + 1, j - 6)): return None
            n = int(x.op_str.split('#')[1], 0) + 1; kc = q; break
        if x.mnemonic in ('bl', 'blr', 'svc') or written_w(x) & {wi}: return None
    if n is None: return None
    if any(insl[z].address + 4 != insl[z + 1].address for z in range(kc, j)): return None
    if any(written_w(insl[z]) & {wi} for z in range(kc + 1, j - 1)): return None
    head, end = insl[kc].address, insl[j].address
    for x in insl:
        if x.mnemonic in ('b', 'bl', 'cbz', 'cbnz', 'tbz', 'tbnz') or x.mnemonic.startswith('b.'):
            if head < x.operands[-1].imm <= end: return None
    tb = a.operands[1].imm + lo
    if tb < 0 or tb + 4 * n > len(IMG): return None
    t = [tb + struct.unpack_from('<i', IMG, tb + 4 * i)[0] for i in range(n)]
    addresses = {x.address for x in insl}
    return t if all(x in addresses and not head < x <= end for x in t) else None
'''

ANCHOR_DEF = 'def jump_zero_extended(insl, j):'
ANCHOR_USE = "                assert tgt, f'jump table {ins.address:x}'"
USE = "                if not tgt: tgt = jump_base_copied(insl, j)   # Torchlight II (tl-patches.py): base copied, then ldrsw x18,[x18,..]\n"

# 2. hle_bigstack.c: x18 kept across the NVN take-over implementations. On Linux glibc and libmali are not built with -ffixed-x18 (Android reserves x18, so the
#    upstream never needed this): after the first Vulkan arena was made on Torchlight II's main thread, x18 came back pointing into the host stack and the next
#    slot read (nn::os::GetTlsValue, sdk+0x331f40) faulted at 0x1f8. The entry saves x18 in its frame (+0xa0, frame 0xb0), reloads it after dm_bigstack_top (C,
#    may call mmap/LOG) and after the implementation returns, on both paths; the no-switch path is a call now (it was a tail jump, which left no point to restore at),
#    and dm_bigstack_caller answers that path's return label with the game's return address dm_bigstack_top recorded.
BS = root / 'dm/host/hle_bigstack.c'
b = BS.read_text()
if 'dm_bigstack_ret1' not in b:
    reps = [
        ('uintptr_t dm_bigstack_top(uintptr_t sp) {\n    if (!dm_guest_as_contains(sp)) return 0;',
         'static __thread void *t_bs_ra1;   // tl-patches.py: the game\'s return address of the take-over in progress on the no-switch path\n'
         'uintptr_t dm_bigstack_top(uintptr_t sp) {\n    t_bs_ra1 = ((void **)sp)[0x98 / 8];\n    if (!dm_guest_as_contains(sp)) return 0;'),
        ('    "    sub sp, sp, #0xa0\\n"\n    "    stp x29, x30, [sp, #0x90]\\n"',
         '    "    sub sp, sp, #0xb0\\n"\n    "    str x18, [sp, #0xa0]\\n"\n    "    stp x29, x30, [sp, #0x90]\\n"'),
        ('    "    mov x17, x0\\n"\n',
         '    "    mov x17, x0\\n"\n    "    ldr x18, [sp, #0xa0]\\n"\n'),
        ('    "    mov sp, x9\\n"\n    "    ldp x29, x30, [sp, #0x90]\\n"\n    "    add sp, sp, #0xa0\\n"\n    "    ret\\n"\n    "1:\\n"\n    "    ldp x29, x30, [sp, #0x90]\\n"\n    "    add sp, sp, #0xa0\\n"\n    "    br x16\\n");',
         '    "    mov sp, x9\\n"\n    "    ldr x18, [sp, #0xa0]\\n"\n    "    ldp x29, x30, [sp, #0x90]\\n"\n    "    add sp, sp, #0xb0\\n"\n    "    ret\\n"\n'
         '    "1:\\n"\n    "    blr x16\\n"\n    ".globl " DM_SYM("dm_bigstack_ret1") "\\n"\n    DM_HIDDEN DM_SYM("dm_bigstack_ret1") "\\n"\n    DM_SYM("dm_bigstack_ret1") ":\\n"\n'
         '    "    ldr x18, [sp, #0xa0]\\n"\n    "    ldp x29, x30, [sp, #0x90]\\n"\n    "    add sp, sp, #0xb0\\n"\n    "    ret\\n");'),
        ('    extern const char dm_bigstack_ret[];\n',
         '    extern const char dm_bigstack_ret[], dm_bigstack_ret1[];\n    if (ra == (void *)dm_bigstack_ret1) return t_bs_ra1;\n'),
    ]
    for o, n in reps:
        assert b.count(o) == 1, 'âncora hle_bigstack: ' + o[:50]
        b = b.replace(o, n)
    BS.write_text(b)
print('tl-patches: hle_bigstack.c ok')

HLE_FS = root / 'dm/host/hle_fs.c'
FS_ANCHOR = '    dm_guest_write_prepare(buf, sz);   // The destination may be a texture pool page'
FS_CODE = r'''    {   // DM_READ_MMAP_MB=<n> (tl-patches.py, Torchlight II): a read of n MB or more maps the file over the guest buffer (MAP_PRIVATE|MAP_FIXED) for its whole pages,
        // pread only for the partial pages at the ends. Torchlight II reads all of DATA.PAK (1.1 GB) into its heap at boot; on a 1 GB console the pages must stay file-backed
        // (clean, droppable) until the game writes them. Needs the buffer and the file offset at the same place within a page; otherwise logged and read as before
        static long long thr = -2; if (thr == -2) { const char *e = getenv("DM_READ_MMAP_MB"); thr = e ? atoll(e) << 20 : 0; }
        if (thr > 0 && (long long)sz >= thr) {
            uintptr_t b = (uintptr_t)buf; long long fo = (long long)(base + off);
            LOG("[fs] big ReadFile %#zx bytes into %p (in-page %#lx), file offset %#llx (in-page %#llx)", sz, buf, (unsigned long)(b & 4095), fo, fo & 4095);
            uintptr_t a0 = (b + 4095) & ~(uintptr_t)4095, a1 = (b + sz) & ~(uintptr_t)4095;
            if ((b & 4095) == (uintptr_t)(fo & 4095) && a1 > a0) {
                void *m = mmap((void *)a0, a1 - a0, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED | MAP_NORESERVE, fd, fo + (long long)(a0 - b));
                if (m == (void *)a0) {
                    size_t hd = a0 - b, tl = b + sz - a1; ssize_t r1 = hd ? pread(fd, buf, hd, fo) : 0, r2 = tl ? pread(fd, (void *)a1, tl, fo + (long long)(a1 - b)) : 0;
                    if (r1 == (ssize_t)hd && r2 == (ssize_t)tl) { *out = sz; LOG("[fs] mapped %#lx bytes of the file over the buffer (head %#zx, tail %#zx by pread)", (unsigned long)(a1 - a0), hd, tl);
                        dm_slots_thread_init();   // glibc (not built with -ffixed-x18) may use x18 as a scratch register in LOG's vfprintf: point it at the slot block again before the guest runs
                        return RES_OK; }
                    LOG("[RED] [fs] mapped, but the end reads came short (%zd/%zu, %zd/%zu): reading the whole buffer", r1, hd, r2, tl);
                } else LOG("[RED] [fs] mmap over the buffer failed (errno %d): reading as before", errno);
            }
        }
    }
'''
f = HLE_FS.read_text()
if 'DM_READ_MMAP_MB' in f and 'dm_slots_thread_init();   // glibc' not in f:
    import subprocess; subprocess.run(['git','-C',str(root),'checkout','dm/host/hle_fs.c'],check=True); f = HLE_FS.read_text()
if 'DM_READ_MMAP_MB' not in f:
    assert f.count(FS_ANCHOR) == 1, 'âncora hle_fs não encontrada'
    f = f.replace(FS_ANCHOR, FS_CODE + FS_ANCHOR)
    HLE_FS.write_text(f)
print('tl-patches: hle_fs.c ok')

if 'def jump_base_copied' not in s:
    assert s.count(ANCHOR_DEF) == 1, 'âncora def não encontrada'
    s = s.replace(ANCHOR_DEF, FUNC + ANCHOR_DEF)
if 'jump_base_copied(insl, j)   #' not in s:
    assert s.count(ANCHOR_USE) == 1, 'âncora assert não encontrada'
    s = s.replace(ANCHOR_USE, USE + ANCHOR_USE)
p.write_text(s)
print('tl-patches: patch_nso.py ok')

# 3. hle_svc.c: the guest's memory in files on Linux (DM_GUEST_FILE=1, DM_GUEST_FILE_DIR=<dir on btrfs/ext4>). Upstream has it for the iPhone/Mac only.
#    R36S (895 MB): the game's heap passes 1.3 GB while a level loads; zram keeps it in RAM (compressed) and the OOM killer ends it. Swap in a loop file froze the
#    console (port-knowledge/entries/memoria-1gb.md). Here the guest block is mapped MAP_SHARED over sparse unlinked files: cold pages are written to the card and
#    dropped as clean file pages. NOCOW on btrfs (rewrites in place), holes punched with fallocate, a thread stops the game (exit 87) under DM_GUEST_FILE_MIN_FREE (default 256M).
SVC = root / 'dm/host/hle_svc.c'
v = SVC.read_text()
SVC_STUB = '#else\nstatic void guest_file_punch(uintptr_t lo, uintptr_t hi) { (void)lo; (void)hi; }'
SVC_LINUX = r'''#elif defined(DM_LINUX_DISPLAY)   // tl-patches.py: the guest in files on Linux
#include <sys/statfs.h>
#include <sys/ioctl.h>
#ifndef FS_IOC_GETFLAGS
#define FS_IOC_GETFLAGS _IOR('f', 1, long)
#define FS_IOC_SETFLAGS _IOW('f', 2, long)
#endif
#ifndef FALLOC_FL_PUNCH_HOLE
#define FALLOC_FL_KEEP_SIZE 0x01
#define FALLOC_FL_PUNCH_HOLE 0x02
#endif
static void guest_file_punch(uintptr_t lo, uintptr_t hi) {
    while (lo < hi) {
        size_t off = lo - (uintptr_t)g_as, k = off / g_gf_chunk, in = off - k * g_gf_chunk, fsz = (int)k == g_gf_n - 1 ? g_reserve - k * g_gf_chunk : g_gf_chunk;
        size_t len = hi - lo < fsz - in ? hi - lo : fsz - in;
        if (!fallocate(g_gf_tab[k], FALLOC_FL_PUNCH_HOLE | FALLOC_FL_KEEP_SIZE, (off_t)in, (off_t)len)) atomic_fetch_add(&g_gf_punched, len);
        else { static _Atomic int nred; if (atomic_fetch_add(&nred, 1) < 4) LOG("[RED] [mem] guest file: punch file %zu +%#zx+%#zx failed (errno %d)", k, in, len, errno); }
        lo += len;
    }
}
static void guest_file_sweep(void);
static double gf_meminfo_kb(const char *key) {   // a /proc/meminfo field in kB, -1 when missing
    FILE *f = fopen("/proc/meminfo", "r"); char line[160]; double r = -1; size_t n = strlen(key);
    if (!f) return -1;
    while (fgets(line, sizeof line, f)) if (!strncmp(line, key, n) && line[n] == ':') { r = atof(line + n + 1); break; }
    fclose(f); return r;
}
static void *guest_file_thread(void *arg) {
    (void)arg; const double M = 1048576.0;
    for (unsigned sec = 1;; sec++) {
        sleep(1);
        if (sec % 10 == 0) guest_file_sweep();
        struct statfs fs; if (fstatfs(g_gf_tab[0], &fs)) continue;
        double avail = (double)fs.f_bavail * fs.f_bsize, dirty = gf_meminfo_kb("Dirty") * 1024.0 + gf_meminfo_kb("Writeback") * 1024.0;
        if (dirty < 0) dirty = 0;
        if (g_gf_min_free && avail - dirty < (double)g_gf_min_free) {
            LOG("[RED] [mem] guest file: %.0f MB free on its disk, %.0f MB dirty still to be written: under %.0f MB left, stopping the game", avail / M, dirty / M, g_gf_min_free / M);
            _exit(87);
        }
        if (sec % 10) continue;
        double held = 0; struct stat st;
        for (int i = 0; i < g_gf_n; i++) if (!fstat(g_gf_tab[i], &st)) held += st.st_blocks * 512.0;
        LOG("[mem] guest file: %.0f MB on disk, %.0f MB given back as holes, %.0f MB free on its disk, dirty+writeback %.0f MB, MemAvailable %.0f MB",
            held / M, atomic_load(&g_gf_punched) / M, avail / M, dirty / M, gf_meminfo_kb("MemAvailable") / 1024.0);
    }
    return NULL;
}
static void guest_file_init_linux(void) {
    const double G = 1073741824.0; const char *e = getenv("DM_GUEST_FILE"), *d = getenv("DM_GUEST_FILE_DIR"), *mf = getenv("DM_GUEST_FILE_MIN_FREE");
    if (!e || atoi(e) <= 0) return;
    if (!d || !*d) { LOG("[RED] [mem] guest memory: anonymous (DM_GUEST_FILE needs DM_GUEST_FILE_DIR on a disk, not tmpfs)"); return; }
    g_gf_min_free = mf && *mf ? env_size("DM_GUEST_FILE_MIN_FREE", 0, 0x100000) : (uint64_t)256 << 20;
    size_t chunk = env_size("DM_GUEST_FILE_CHUNK", (size_t)64 << 20, 0x100000); if (!chunk) chunk = (size_t)1 << 30;
    if ((g_reserve + chunk - 1) / chunk > GF_MAX) chunk = ((g_reserve + GF_MAX - 1) / GF_MAX + 0xfffff) & ~(size_t)0xfffff;
    int n = (int)((g_reserve + chunk - 1) / chunk), made = 0, ok = 1, nocow = 0; char path[1100], why[300] = "";
    for (int k = 0; ok && k < n; k++) {
        snprintf(path, sizeof path, "%s/guest-%d-%d.mem", d, (int)getpid(), k);
        unlink(path);
        if ((g_gf_tab[k] = open(path, O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600)) < 0) { snprintf(why, sizeof why, "cannot create %s, errno %d", path, errno); ok = 0; break; }
        made++;
        if (unlink(path)) { snprintf(why, sizeof why, "cannot unlink %s, errno %d", path, errno); ok = 0; break; }
        int fl = 0; if (!ioctl(g_gf_tab[k], FS_IOC_GETFLAGS, &fl)) { fl |= 0x00800000; if (!ioctl(g_gf_tab[k], FS_IOC_SETFLAGS, &fl)) nocow++; }   // FS_NOCOW_FL, while empty
        size_t sz = k == n - 1 ? g_reserve - (size_t)k * chunk : chunk; uint8_t *at = g_as + (size_t)k * chunk;
        if (ftruncate(g_gf_tab[k], (off_t)sz)) { snprintf(why, sizeof why, "cannot size file %d to %.2f GB, errno %d", k, sz / G, errno); ok = 0; }
        else if (mmap(at, sz, PROT_NONE, MAP_SHARED | MAP_FIXED, g_gf_tab[k], 0) != at) { snprintf(why, sizeof why, "cannot map file %d, errno %d", k, errno); ok = 0; }
    }
    struct statfs fs; if (ok && fstatfs(g_gf_tab[0], &fs)) { snprintf(why, sizeof why, "fstatfs errno %d", errno); ok = 0; }
    if (!ok) {
        for (int k = 0; k < made; k++) close(g_gf_tab[k]);
        if (mmap(g_as, g_reserve, PROT_NONE, MAP_PRIVATE | MAP_ANON | MAP_FIXED | DM_NORESERVE, -1, 0) != g_as) die("reserve guest AS again after DM_GUEST_FILE (errno %d)", errno);
        LOG("[RED] [mem] guest memory: anonymous (DM_GUEST_FILE: %s)", why); return;
    }
    g_gf_n = n; g_gf_chunk = chunk;
    { const char *pu = getenv("DM_GUEST_FILE_PUNCH"); if (pu && *pu) g_gf_punch = atoi(pu) > 0; }
    LOG("[mem] guest memory: %d files of %.2f GB in %s (unlinked, sparse, shared, NOCOW %d/%d), %.2f GB in all, %.0f MB free, stop under %.0f MB",
        n, chunk / G, d, nocow, n, g_reserve / G, (double)fs.f_bavail * fs.f_bsize / 1048576.0, g_gf_min_free / 1048576.0);
    pthread_t th; if (!pthread_create(&th, NULL, guest_file_thread, NULL)) pthread_detach(th);
    else LOG("[RED] [mem] guest file: no watch thread");
}
'''
SVC_INIT_OLD = '    const char *e = getenv("DM_GUEST_FILE"); if (e && atoi(e) > 0) LOG("[RED] [mem] guest memory: anonymous (DM_GUEST_FILE is not supported on Android)");'
SVC_INIT_NEW = '#ifdef DM_LINUX_DISPLAY\n    guest_file_init_linux();   // tl-patches.py\n#else\n' + SVC_INIT_OLD + '\n#endif'
if 'guest_file_init_linux' not in v:
    assert v.count(SVC_STUB) == 1 and v.count(SVC_INIT_OLD) == 1, 'âncora hle_svc'
    v = v.replace(SVC_STUB, SVC_LINUX + SVC_STUB).replace(SVC_INIT_OLD, SVC_INIT_NEW)
    SVC.write_text(v)
print('tl-patches: hle_svc.c ok')
