/*
 * elf_loader.c -- carrega uma .so Android arm64 num processo glibc.
 *
 * Suporta N segmentos PT_LOAD, relocações RELATIVE/ABS64/GLOB_DAT/JUMP_SLOT
 * (inclusive ABS64 para símbolos externos) e busca de símbolos por DT_GNU_HASH.
 * Os imports são resolvidos por uma função fornecida pelo chamador.
 */
#define _GNU_SOURCE
#include "elf_loader.h"

#include <elf.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

so_module g_so;
void *text_base;
size_t text_size;

#define LOG(...) fprintf(stderr, "[loader] " __VA_ARGS__)

static uint32_t gnu_hash_count(const uint32_t *h) {
  uint32_t nbuckets = h[0], symoffset = h[1], bloom_size = h[2];
  const uint64_t *bloom = (const uint64_t *)(h + 4);
  const uint32_t *buckets = (const uint32_t *)(bloom + bloom_size);
  const uint32_t *chain = buckets + nbuckets;
  uint32_t last = 0;
  for (uint32_t i = 0; i < nbuckets; i++)
    if (buckets[i] > last) last = buckets[i];
  if (last < symoffset) return symoffset;
  while (!(chain[last - symoffset] & 1)) last++;
  return last + 1;
}

static uint32_t gnu_hash(const char *s) {
  uint32_t h = 5381;
  for (; *s; s++) h = (h << 5) + h + (uint8_t)*s;
  return h;
}

static uint32_t elf_hash(const char *s) {
  uint32_t h = 0, g;
  while (*s) {
    h = (h << 4) + (uint8_t)*s++;
    if ((g = h & 0xf0000000)) h ^= g >> 24;
    h &= ~g;
  }
  return h;
}

void *so_sym(so_module *m, const char *name) {
  const Elf64_Sym *syms = m->dynsym;
  if (m->gnu_hash) {
    const uint32_t *h = m->gnu_hash;
    uint32_t nbuckets = h[0], symoffset = h[1], bloom_size = h[2];
    const uint64_t *bloom = (const uint64_t *)(h + 4);
    const uint32_t *buckets = (const uint32_t *)(bloom + bloom_size);
    const uint32_t *chain = buckets + nbuckets;
    uint32_t hv = gnu_hash(name);
    uint32_t i = buckets[hv % nbuckets];
    if (i >= symoffset) {
      for (;; i++) {
        uint32_t ch = chain[i - symoffset];
        if ((ch | 1) == (hv | 1) && strcmp(m->dynstr + syms[i].st_name, name) == 0 &&
            syms[i].st_shndx != SHN_UNDEF)
          return m->base + syms[i].st_value;
        if (ch & 1) break;
      }
    }
  }
  if (m->sysv_hash) {
    const uint32_t *h = m->sysv_hash;
    uint32_t nbuckets = h[0];
    const uint32_t *buckets = h + 2;
    const uint32_t *chains = buckets + nbuckets;
    uint32_t hv = elf_hash(name);
    for (uint32_t i = buckets[hv % nbuckets]; i != STN_UNDEF; i = chains[i]) {
      if (strcmp(m->dynstr + syms[i].st_name, name) == 0 && syms[i].st_shndx != SHN_UNDEF)
        return m->base + syms[i].st_value;
    }
  }
  return NULL;
}

const char *so_addr_name(so_module *m, uintptr_t addr, uintptr_t *off) {
  if ((!m->gnu_hash && !m->sysv_hash) || addr < (uintptr_t)m->base || addr >= (uintptr_t)m->base + m->span)
    return NULL;
  const Elf64_Sym *syms = m->dynsym;
  uint32_t n = m->gnu_hash ? gnu_hash_count(m->gnu_hash) : m->sysv_hash[1];
  uintptr_t rel = addr - (uintptr_t)m->base, best = 0;
  const char *bn = NULL;
  for (uint32_t i = 1; i < n; i++) {
    if (syms[i].st_shndx == SHN_UNDEF || ELF64_ST_TYPE(syms[i].st_info) != STT_FUNC) continue;
    if (syms[i].st_value <= rel && syms[i].st_value >= best) {
      best = syms[i].st_value;
      bn = m->dynstr + syms[i].st_name;
    }
  }
  if (off) *off = rel - best;
  return bn;
}

static void apply_rela(so_module *m, const Elf64_Rela *r, size_t n, so_resolver resolve) {
  const Elf64_Sym *syms = m->dynsym;
  for (size_t i = 0; i < n; i++) {
    uint64_t *p = (uint64_t *)(m->base + r[i].r_offset);
    uint32_t type = ELF64_R_TYPE(r[i].r_info);
    uint32_t si = ELF64_R_SYM(r[i].r_info);
    if (type == R_AARCH64_RELATIVE) {
      *p = (uint64_t)m->base + r[i].r_addend;
      continue;
    }
    if (type != R_AARCH64_ABS64 && type != R_AARCH64_GLOB_DAT && type != R_AARCH64_JUMP_SLOT) {
      LOG("relocação não suportada tipo %u em 0x%lx\n", type, (unsigned long)r[i].r_offset);
      m->unresolved++;
      continue;
    }
    const Elf64_Sym *s = &syms[si];
    const char *name = m->dynstr + s->st_name;
    uint64_t val;
    if (s->st_shndx != SHN_UNDEF) {
      /* símbolo definido na própria .so: nunca trocar (a libc++ dela não é a do sistema) */
      val = (uint64_t)m->base + s->st_value;
    } else {
      void *a = resolve(name);
      if (!a) {
        if (ELF64_ST_BIND(s->st_info) != STB_WEAK) {
          LOG("import NÃO resolvido: %s\n", name);
          m->unresolved++;
        }
        val = 0;
      } else {
        val = (uint64_t)a;
      }
    }
    *p = val + r[i].r_addend;
  }
}

int so_load_file(so_module *m, const char *path, so_resolver resolve) {
  memset(m, 0, sizeof(*m));
  int fd = open(path, O_RDONLY);
  if (fd < 0) { LOG("não abriu %s\n", path); return -1; }
  struct stat st;
  fstat(fd, &st);
  uint8_t *file = mmap(NULL, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
  close(fd);
  if (file == MAP_FAILED) return -1;

  Elf64_Ehdr *eh = (Elf64_Ehdr *)file;
  if (memcmp(eh->e_ident, ELFMAG, SELFMAG) || eh->e_ident[EI_CLASS] != ELFCLASS64 ||
      eh->e_machine != EM_AARCH64) {
    LOG("%s não é ELF64 AArch64\n", path);
    return -1;
  }
  Elf64_Phdr *ph = (Elf64_Phdr *)(file + eh->e_phoff);
  uint64_t lo = ~0ull, hi = 0;
  for (int i = 0; i < eh->e_phnum; i++) {
    if (ph[i].p_type != PT_LOAD) continue;
    if (ph[i].p_vaddr < lo) lo = ph[i].p_vaddr;
    if (ph[i].p_vaddr + ph[i].p_memsz > hi) hi = ph[i].p_vaddr + ph[i].p_memsz;
  }
  long pg = sysconf(_SC_PAGESIZE);
  lo &= ~(uint64_t)(pg - 1);
  hi = (hi + pg - 1) & ~(uint64_t)(pg - 1);
  m->span = hi - lo;
  uint8_t *mem = mmap(NULL, m->span, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
  if (mem == MAP_FAILED) { LOG("mmap %zu falhou\n", m->span); return -1; }
  m->base = mem - lo;

  Elf64_Dyn *dyn = NULL;
  for (int i = 0; i < eh->e_phnum; i++) {
    if (ph[i].p_type == PT_LOAD) {
      memcpy(m->base + ph[i].p_vaddr, file + ph[i].p_offset, ph[i].p_filesz);
      if (ph[i].p_flags & PF_X) {
        m->text = m->base + ph[i].p_vaddr;
        m->text_size = ph[i].p_memsz;
      }
    } else if (ph[i].p_type == PT_DYNAMIC) {
      dyn = (Elf64_Dyn *)(m->base + ph[i].p_vaddr);
    } else if (ph[i].p_type == PT_PHDR) {
      m->phdr = m->base + ph[i].p_vaddr;
    }
  }
  m->phnum = eh->e_phnum;
  if (!m->phdr) m->phdr = m->base + eh->e_phoff; /* 1º PT_LOAD cobre o cabeçalho */
  munmap(file, st.st_size);
  if (!dyn) { LOG("sem PT_DYNAMIC\n"); return -1; }

  const Elf64_Rela *rela = NULL, *jmprel = NULL;
  size_t relasz = 0, jmprelsz = 0;
  for (Elf64_Dyn *d = dyn; d->d_tag != DT_NULL; d++) {
    switch (d->d_tag) {
    case DT_SYMTAB: m->dynsym = m->base + d->d_un.d_ptr; break;
    case DT_STRTAB: m->dynstr = (const char *)(m->base + d->d_un.d_ptr); break;
    case DT_GNU_HASH: m->gnu_hash = (const uint32_t *)(m->base + d->d_un.d_ptr); break;
    case DT_HASH: m->sysv_hash = (const uint32_t *)(m->base + d->d_un.d_ptr); break;
    case DT_RELA: rela = (const Elf64_Rela *)(m->base + d->d_un.d_ptr); break;
    case DT_RELASZ: relasz = d->d_un.d_val; break;
    case DT_JMPREL: jmprel = (const Elf64_Rela *)(m->base + d->d_un.d_ptr); break;
    case DT_PLTRELSZ: jmprelsz = d->d_un.d_val; break;
    case DT_INIT_ARRAY: m->init_array = (uintptr_t)(m->base + d->d_un.d_ptr); break;
    case DT_INIT_ARRAYSZ: m->init_array_sz = d->d_un.d_val; break;
    case DT_FINI_ARRAY: m->fini_array = (uintptr_t)(m->base + d->d_un.d_ptr); break;
    case DT_FINI_ARRAYSZ: m->fini_array_sz = d->d_un.d_val; break;
    case DT_INIT: LOG("aviso: DT_INIT presente (não executado)\n"); break;
    }
  }
  text_base = m->text;
  text_size = m->text_size;

  if (rela) apply_rela(m, rela, relasz / sizeof(Elf64_Rela), resolve);
  if (jmprel) apply_rela(m, jmprel, jmprelsz / sizeof(Elf64_Rela), resolve);

  /* texto: R+X; resto continua RW (RELRO não é reprotegido) */
  uintptr_t ts = (uintptr_t)m->text & ~(uintptr_t)(pg - 1);
  uintptr_t te = ((uintptr_t)m->text + m->text_size + pg - 1) & ~(uintptr_t)(pg - 1);
  if (mprotect((void *)ts, te - ts, PROT_READ | PROT_EXEC) != 0) {
    LOG("mprotect RX falhou\n");
    return -1;
  }
  __builtin___clear_cache((char *)ts, (char *)te);
  LOG("%s carregada em %p (span %zu KB, texto %p+%zu), %d imports sem resolução\n", path,
      m->base, m->span >> 10, m->text, m->text_size, m->unresolved);
  return 0;
}

void so_run_init(so_module *m) {
  if (!m->init_array) return;
  void (**fn)(void) = (void (**)(void))m->init_array;
  size_t n = m->init_array_sz / sizeof(void *);
  LOG("executando %zu construtores\n", n);
  for (size_t i = 0; i < n; i++) {
    if (fn[i] && (uintptr_t)fn[i] != (uintptr_t)-1) fn[i]();
  }
}
