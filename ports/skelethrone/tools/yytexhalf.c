// yytexhalf: reduz páginas de textura .yytex do GameMaker (QOI antigo, cabeçalho "fioq") pela metade.
// Uso: yytexhalf <entrada.yytex> <saida.yytex> [min_lado]
//   Páginas com lado < min_lado (padrão 512) são copiadas sem mudança.
//   Redução 2x2 com média ponderada pelo alfa. Recodifica e confere decodificando de novo.
// Formato (igual ao QoiConverter do UndertaleModTool): "fioq", u16 largura, u16 altura, u32 tamanho dos dados,
// depois blocos INDEX/RUN_8/RUN_16/DIFF_8/DIFF_16/DIFF_24/COLOR; hash do índice = (r^g^b^a) & 63.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *readall(const char *p, size_t *n) {
    FILE *f = fopen(p, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    *n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = malloc(*n);
    if (fread(b, 1, *n, f) != *n) { fclose(f); free(b); return NULL; }
    fclose(f);
    return b;
}

// decodifica para RGBA (na ordem dos canais do arquivo)
static int decode(const uint8_t *d, size_t n, int *pw, int *ph, uint8_t **out) {
    if (n < 12 || memcmp(d, "fioq", 4)) return -1;
    int w = d[4] | d[5] << 8, h = d[6] | d[7] << 8;
    uint32_t len = d[8] | d[9] << 8 | d[10] << 16 | (uint32_t)d[11] << 24;
    if (12 + (size_t)len > n) return -2;
    const uint8_t *s = d + 12, *e = s + len;
    uint8_t *px = malloc((size_t)w * h * 4);
    uint8_t idx[256] = {0};
    uint8_t r = 0, g = 0, b = 0, a = 255;
    int run = 0;
    for (size_t i = 0; i < (size_t)w * h; i++) {
        if (run > 0) run--;
        else if (s < e) {
            uint8_t b1 = *s++;
            if ((b1 & 0xc0) == 0x00) {
                int k = (b1 & 0x3f) << 2;
                r = idx[k]; g = idx[k + 1]; b = idx[k + 2]; a = idx[k + 3];
            } else if ((b1 & 0xe0) == 0x40) {
                run = b1 & 0x1f;
            } else if ((b1 & 0xe0) == 0x60) {
                uint8_t b2 = *s++;
                run = (((b1 & 0x1f) << 8) | b2) + 32;
            } else if ((b1 & 0xc0) == 0x80) {
                r += ((b1 >> 4) & 3) - 2; g += ((b1 >> 2) & 3) - 2; b += (b1 & 3) - 2;
            } else if ((b1 & 0xe0) == 0xc0) {
                uint8_t b2 = *s++;
                r += (b1 & 0x1f) - 16; g += (b2 >> 4) - 8; b += (b2 & 0x0f) - 8;
            } else if ((b1 & 0xf0) == 0xe0) {
                uint8_t b2 = *s++, b3 = *s++;
                r += (((b1 & 0x0f) << 1) | (b2 >> 7)) - 16;
                g += ((b2 & 0x7c) >> 2) - 16;
                b += (((b2 & 0x03) << 3) | ((b3 & 0xe0) >> 5)) - 16;
                a += (b3 & 0x1f) - 16;
            } else {
                if (b1 & 8) r = *s++;
                if (b1 & 4) g = *s++;
                if (b1 & 2) b = *s++;
                if (b1 & 1) a = *s++;
            }
            int k = ((r ^ g ^ b ^ a) & 63) << 2;
            idx[k] = r; idx[k + 1] = g; idx[k + 2] = b; idx[k + 3] = a;
        }
        px[i * 4] = r; px[i * 4 + 1] = g; px[i * 4 + 2] = b; px[i * 4 + 3] = a;
    }
    if (s != e) fprintf(stderr, "aviso: sobraram %ld bytes do fluxo QOI\n", (long)(e - s));
    *pw = w; *ph = h; *out = px;
    return 0;
}

static size_t encode(const uint8_t *px, int w, int h, uint8_t *o) {
    uint8_t *p = o + 12;
    uint8_t idx[256] = {0};
    uint8_t pr = 0, pg = 0, pb = 0, pa = 255;
    int run = 0;
    size_t total = (size_t)w * h;
    for (size_t i = 0; i < total; i++) {
        uint8_t r = px[i * 4], g = px[i * 4 + 1], b = px[i * 4 + 2], a = px[i * 4 + 3];
        int same = r == pr && g == pg && b == pb && a == pa;
        if (same) run++;
        if (run > 0 && (!same || run == 0x2020 || i == total - 1)) {
            if (run < 33) *p++ = 0x40 | (run - 1);
            else { run -= 33; *p++ = 0x60 | (run >> 8); *p++ = run & 0xff; }
            run = 0;
        }
        if (!same) {
            int k = ((r ^ g ^ b ^ a) & 63) << 2;
            if (idx[k] == r && idx[k + 1] == g && idx[k + 2] == b && idx[k + 3] == a) {
                *p++ = 0x00 | (k >> 2);
            } else {
                idx[k] = r; idx[k + 1] = g; idx[k + 2] = b; idx[k + 3] = a;
                int vr = r - pr, vg = g - pg, vb = b - pb, va = a - pa;
                if (va == 0 && vr > -3 && vr < 2 && vg > -3 && vg < 2 && vb > -3 && vb < 2) {
                    *p++ = 0x80 | ((vr + 2) << 4) | ((vg + 2) << 2) | (vb + 2);
                } else if (va == 0 && vr > -17 && vr < 16 && vg > -9 && vg < 8 && vb > -9 && vb < 8) {
                    *p++ = 0xc0 | (vr + 16);
                    *p++ = ((vg + 8) << 4) | (vb + 8);
                } else if (vr > -17 && vr < 16 && vg > -17 && vg < 16 && vb > -17 && vb < 16 && va > -17 && va < 16) {
                    *p++ = 0xe0 | ((vr + 16) >> 1);
                    *p++ = (((vr + 16) & 1) << 7) | ((vg + 16) << 2) | ((vb + 16) >> 3);
                    *p++ = (((vb + 16) & 7) << 5) | (va + 16);
                } else {
                    *p++ = 0xf0 | (vr ? 8 : 0) | (vg ? 4 : 0) | (vb ? 2 : 0) | (va ? 1 : 0);
                    if (vr) *p++ = r;
                    if (vg) *p++ = g;
                    if (vb) *p++ = b;
                    if (va) *p++ = a;
                }
            }
            // o decodificador atualiza o índice a cada bloco decodificado (inclusive INDEX): já está igual
        }
        pr = r; pg = g; pb = b; pa = a;
    }
    uint32_t len = p - (o + 12);
    memcpy(o, "fioq", 4);
    o[4] = w & 0xff; o[5] = w >> 8; o[6] = h & 0xff; o[7] = h >> 8;
    o[8] = len; o[9] = len >> 8; o[10] = len >> 16; o[11] = len >> 24;
    return 12 + len;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "uso: %s entrada saida [min_lado]\n", argv[0]); return 2; }
    int minside = argc > 3 ? atoi(argv[3]) : 512;
    size_t n;
    uint8_t *d = readall(argv[1], &n);
    if (!d) { perror(argv[1]); return 1; }
    int w, h;
    uint8_t *px;
    int rc = decode(d, n, &w, &h, &px);
    if (rc) { fprintf(stderr, "%s: decodificação falhou (%d)\n", argv[1], rc); return 1; }
    FILE *f = fopen(argv[2], "wb");
    if (!f) { perror(argv[2]); return 1; }
    if (w < minside || h < minside || (w & 1) || (h & 1)) {
        fwrite(d, 1, n, f);
        fclose(f);
        printf("%s %dx%d copiado\n", argv[1], w, h);
        return 0;
    }
    int W = w / 2, H = h / 2;
    uint8_t *q = malloc((size_t)W * H * 4);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            unsigned sa = 0, sr = 0, sg = 0, sb = 0;
            for (int dy = 0; dy < 2; dy++)
                for (int dx = 0; dx < 2; dx++) {
                    const uint8_t *s = px + (((size_t)(y * 2 + dy) * w) + (x * 2 + dx)) * 4;
                    sa += s[3]; sr += s[0] * s[3]; sg += s[1] * s[3]; sb += s[2] * s[3];
                }
            uint8_t *o = q + ((size_t)y * W + x) * 4;
            if (sa) { o[0] = (sr + sa / 2) / sa; o[1] = (sg + sa / 2) / sa; o[2] = (sb + sa / 2) / sa; }
            else { o[0] = o[1] = o[2] = 0; }
            o[3] = (sa + 2) / 4;
        }
    uint8_t *enc = malloc((size_t)W * H * 5 + 64);
    size_t m = encode(q, W, H, enc);
    // conferência: decodifica de novo e compara
    int w2, h2;
    uint8_t *chk;
    if (decode(enc, m, &w2, &h2, &chk) || w2 != W || h2 != H || memcmp(chk, q, (size_t)W * H * 4)) {
        fprintf(stderr, "%s: conferência falhou\n", argv[1]);
        return 1;
    }
    fwrite(enc, 1, m, f);
    fclose(f);
    printf("%s %dx%d -> %dx%d %zu -> %zu\n", argv[1], w, h, W, H, n, m);
    return 0;
}
