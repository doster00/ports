/* chunkinfo: blocos de um .pkg do Hades (tamanho comprimido/descomprimido) e entradas que cruzam blocos */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static size_t lz4(const uint8_t *s, size_t n, uint8_t *o, size_t cap) {
    size_t i = 0, w = 0;
    while (i < n) { unsigned t = s[i++]; size_t lit = t >> 4;
        if (lit == 15) { unsigned b; do { b = s[i++]; lit += b; } while (b == 255); }
        if (w + lit > cap) return 0; memcpy(o + w, s + i, lit); w += lit; i += lit; if (i >= n) break;
        size_t off = s[i] | s[i + 1] << 8; i += 2; size_t ml = t & 15;
        if (ml == 15) { unsigned b; do { b = s[i++]; ml += b; } while (b == 255); } ml += 4;
        if (!off || off > w || w + ml > cap) return 0; for (size_t k = 0; k < ml; k++) { o[w] = o[w - off]; w++; } }
    return w; }
int main(int c, char **v) { for (int a = 1; a < c; a++) {
    FILE *f = fopen(v[a], "rb"); fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(n); fread(d, 1, n, f); fclose(f);
    size_t cap = (size_t)n * 8 + (64u << 20), un = 0; uint8_t *u = malloc(cap);
    size_t starts[512]; int nc = 0; long i = 4; size_t maxc = 0;
    while (i + 5 <= n) { int flag = d[i]; uint32_t len = be32(d + i + 1); i += 5; starts[nc++] = un; size_t r;
        if (flag) r = lz4(d + i, len, u + un, cap - un); else { memcpy(u + un, d + i, len); r = len; }
        if (r > maxc) maxc = r; un += r; i += len; }
    starts[nc] = un;
    /* entradas: marca onde comecam; checa se alguma termina em bloco diferente */
    size_t p = 0; int cross = 0, ents = 0, chunkend_marks = 0; int ci = 0;
    while (p < un) { int t = u[p++];
        if (t == 0xAD || t == 0xAA) { uint32_t sl = 0; int sh = 0; unsigned b; do { b = u[p++]; sl |= (b & 0x7f) << sh; sh += 7; } while (b & 0x80);
            size_t st = p - 1; p += sl; uint32_t sz = be32(u + p); p += 4 + sz; ents++;
            while (ci < nc && starts[ci + 1] <= st) ci++; if (p > starts[ci + 1]) cross++; }
        else if (t == 0xBE) { chunkend_marks++; /* fim de bloco: pula para o proximo inicio */
            while (ci < nc && starts[ci + 1] <= p - 1) ci++; p = starts[ci + 1]; }
        else if (t == 0xFF) break; else { printf("  tag 0x%02x em %zu\n", t, p - 1); break; } }
    printf("%s: versao %08x, %d blocos, maior bloco descomprimido %zu, %d entradas, %d cruzam bloco, %d marcas 0xBE\n", v[a], be32(d), nc, maxc, ents, cross, chunkend_marks);
    free(u); free(d); } return 0; }
