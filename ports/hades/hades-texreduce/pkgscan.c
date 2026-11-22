/* pkgscan: lista as texturas de pacotes .pkg do Hades (iOS, versao 7, blocos LZ4).
 * uso: pkgscan arquivo.pkg ...   ->  uma linha por textura: pacote formato largura altura mips bytes nome */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static size_t lz4(const uint8_t *s, size_t n, uint8_t *o, size_t cap)
{
    size_t i = 0, w = 0;
    while (i < n) {
        unsigned t = s[i++];
        size_t lit = t >> 4;
        if (lit == 15) { unsigned b; do { b = s[i++]; lit += b; } while (b == 255); }
        if (w + lit > cap) return 0;
        memcpy(o + w, s + i, lit); w += lit; i += lit;
        if (i >= n) break;
        size_t off = s[i] | s[i + 1] << 8; i += 2;
        size_t ml = t & 15;
        if (ml == 15) { unsigned b; do { b = s[i++]; ml += b; } while (b == 255); }
        ml += 4;
        if (off == 0 || off > w || w + ml > cap) return 0;
        for (size_t k = 0; k < ml; k++) { o[w] = o[w - off]; w++; }
    }
    return w;
}

int main(int argc, char **argv)
{
    for (int a = 1; a < argc; a++) {
        FILE *f = fopen(argv[a], "rb");
        if (!f) { perror(argv[a]); continue; }
        fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
        uint8_t *d = malloc(n);
        if (fread(d, 1, n, f) != (size_t)n) { fclose(f); free(d); continue; }
        fclose(f);
        size_t cap = (size_t)n * 8 + (64u << 20), un = 0;
        uint8_t *u = malloc(cap);
        long i = 4;
        while (i + 5 <= n) {
            int flag = d[i]; uint32_t len = be32(d + i + 1); i += 5;
            if (flag) { size_t r = lz4(d + i, len, u + un, cap - un); if (!r) { fprintf(stderr, "%s: LZ4 falhou\n", argv[a]); break; } un += r; }
            else { memcpy(u + un, d + i, len); un += len; }
            i += len;
        }
        const char *base = strrchr(argv[a], '/'); base = base ? base + 1 : argv[a];
        size_t p = 0;
        while (p < un) {
            int t = u[p++];
            if (t == 0xAD || t == 0xAA) {
                uint32_t sl = 0; int sh = 0; unsigned b;
                do { b = u[p++]; sl |= (b & 0x7f) << sh; sh += 7; } while (b & 0x80);
                char name[512]; size_t cl = sl < 511 ? sl : 511; memcpy(name, u + p, cl); name[cl] = 0; p += sl;
                uint32_t size = be32(u + p); p += 4;
                const uint8_t *q = u + p;
                printf("%s %u %u %u %u %u %s\n", base, le32(q + 10), le32(q + 14), le32(q + 18), le32(q + 22), le32(q + 26), name);
                p += size;
            } else if (t == 0xBE || t == 0xFF) {
                if (t == 0xFF) break;
            } else { fprintf(stderr, "%s: entrada 0x%02x desconhecida em %zu\n", base, t, p - 1); break; }
        }
        free(u); free(d);
    }
    return 0;
}
