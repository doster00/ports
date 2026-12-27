/* Lone Fungus: Greencap.dat (691 MB) mapeado do romfs.section em vez de copiado para o heap.
 *
 * O jogo aloca um buffer do tamanho do arquivo e uma thread própria o preenche em blocos de 16 MB
 * (main+0x153e94: bl fread, x0 = destino, x2 = bytes, x20 = deslocamento no arquivo). No R36S (895 MB) isso não cabe.
 * O bl passa a chamar lf_dat_read, que mapeia o trecho com MAP_PRIVATE por cima do destino: páginas limpas, lidas sob
 * demanda e recuperáveis pelo kernel; escrita do jogo vira cópia privada só da página tocada.
 * LF_DAT_MMAP=0 volta a copiar (pread). Sem alinhamento de 4 KiB, copia também. */
#ifndef LF_DAT_H
#define LF_DAT_H
#include "lf_dat_contract.h" /* gerado pelo prepare.py: LF_DAT_SITE, LF_DAT_OPCODE, LF_DAT_OFFSET, LF_DAT_SIZE */

__attribute__((used)) uint64_t lf_dat_read(uint8_t *dest, uint64_t one, uint64_t size, void *file, uint64_t offset) {
    (void)file;
    if (one != 1 || offset > LF_DAT_SIZE || size > LF_DAT_SIZE - offset) stop("LF_DAT_RANGE", LF_DAT_SITE, offset, 24);
    static int on = -1;
    if (on < 0) { const char *e = getenv("LF_DAT_MMAP"); on = !(e && e[0] == '0'); }
    const uint64_t fo = ROMFS_OFFSET + LF_DAT_OFFSET + offset;
    uint64_t head = (0 - (uint64_t)(uintptr_t)dest) & 4095, done = 0, body = 0;
    if (on && size > 8192 && ((fo + head) & 4095) == 0) {
        body = (size - head) & ~4095ULL;
        void *want = dest + head;
        if (mmap(want, body, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_FIXED, romfs_fd, (off_t)(fo + head)) != want)
            stop("LF_DAT_MMAP", LF_DAT_SITE, (uint64_t)errno, 21);
    }
    struct line l = {0}; text(&l, "LF_DAT offset="); hex(&l, offset); text(&l, " size="); hex(&l, size);
    text(&l, " dest="); hex(&l, (uint64_t)(uintptr_t)dest); text(&l, " mapped="); hex(&l, body); emit(&l);
    while (done < size) {
        if (body && done == head) { done += body; continue; }
        uint64_t n = (body && done < head) ? head - done : size - done;
        ssize_t got = pread(romfs_fd, dest + done, n, (off_t)(fo + done));
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) stop("LF_DAT_READ", LF_DAT_SITE, offset + done, 21);
        done += (uint64_t)got;
    }
    return size;
}
__asm__(".text\n.p2align 2\n.globl lf_dat_stub\nlf_dat_stub:\n mov x4, x20\n b lf_dat_read\n");
extern void lf_dat_stub(void);

static void lf_dat_install(void) {
    uint32_t *site = (uint32_t *)(uintptr_t)LF_DAT_SITE;
    if (site[0] != LF_DAT_OPCODE) stop("LF_DAT_OPCODE_MISMATCH", LF_DAT_SITE, site[0], 24);
    int64_t d = (int64_t)((uint64_t)(uintptr_t)lf_dat_stub - LF_DAT_SITE);
    if (d < -(1LL << 27) || d >= (1LL << 27)) stop("LF_DAT_BRANCH_RANGE", LF_DAT_SITE, (uint64_t)d, 24);
    void *page = (void *)(uintptr_t)(LF_DAT_SITE & ~4095ULL);
    if (mprotect(page, 4096, PROT_READ | PROT_WRITE)) stop("LF_DAT_MPROTECT_RW", LF_DAT_SITE, (uint64_t)errno, 21);
    site[0] = 0x94000000U | (uint32_t)((d >> 2) & 0x3ffffff);
    __builtin___clear_cache((char *)site, (char *)(site + 1));
    if (mprotect(page, 4096, PROT_READ | PROT_EXEC)) stop("LF_DAT_MPROTECT_RX", LF_DAT_SITE, (uint64_t)errno, 21);
    printf("LF_DAT hook site=0x%llx\n", (unsigned long long)LF_DAT_SITE);
}
#endif
