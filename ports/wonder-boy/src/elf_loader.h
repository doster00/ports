/* elf_loader.h -- carregador mínimo de .so Android arm64 (bionic) em Linux/glibc */
#ifndef ELF_LOADER_H
#define ELF_LOADER_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
  const char *name;
  void *addr;
} so_override;

/* resolve um import: devolve endereço ou NULL */
typedef void *(*so_resolver)(const char *name);

typedef struct {
  uint8_t *base;   /* endereço de carga (vaddr 0) */
  size_t span;     /* tamanho total mapeado */
  uint8_t *text;   /* início do segmento executável */
  size_t text_size;
  const void *phdr;
  int phnum;
  /* tabelas dinâmicas */
  const void *dynsym;
  const char *dynstr;
  const uint32_t *gnu_hash;
  const uint32_t *sysv_hash;
  uintptr_t init_array, fini_array;
  size_t init_array_sz, fini_array_sz;
  int unresolved;
} so_module;

extern so_module g_so;
/* usados pelo shim de áudio do NextOS */
extern void *text_base;
extern size_t text_size;

int so_load_file(so_module *m, const char *path, so_resolver resolve);
void so_run_init(so_module *m);
void *so_sym(so_module *m, const char *name);
/* devolve nome do símbolo exportado mais próximo abaixo de addr (diagnóstico) */
const char *so_addr_name(so_module *m, uintptr_t addr, uintptr_t *off);

#endif
