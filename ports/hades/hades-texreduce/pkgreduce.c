/* pkgreduce: reduz a memoria de textura de um pacote .pkg do Hades (versao iOS, formato 7).
 *
 * O motor ja usa tres formatos ASTC nos pacotes: codigo 32 = 5x5 (5,12 bits/pixel), 33 = 6x6 (3,56) e
 * 34 = 8x8 (2,0). Cada textura 5x5/6x6 sem mipmaps e decodificada e recodificada em 8x8 com o astcenc,
 * mantendo largura e altura: as coordenadas dos atlas (no .pkg_manifest) continuam valendo.
 *
 * Formato do .pkg: u32 BE versao (0x20000007; 0x20000000 = blocos comprimidos), depois blocos
 * [u8 comprimido][u32 BE tamanho][dados LZ4 em bloco]. Descomprimido, cada bloco tem entradas e termina em
 * 0xBE (ultimo bloco: 0xFF). Entrada de textura: 0xAD, nome (tamanho 7-bit varint), u32 BE tamanho, XNB:
 * "XNBw" u8 versao u8 flags u32 LE tamanho_xnb, depois u32 LE formato, largura, altura, mips, bytes, dados.
 * Nenhuma entrada atravessa blocos.
 *
 * --metade (consoles de 1 GB com tela pequena, como o R36S): cada textura ASTC (5x5, 6x6 e 8x8) cai para
 * metade da largura e da altura, no mesmo bloco, 1/4 da memoria. O cabecalho XNB continua dizendo a largura
 * e a altura originais (o motor calcula delas as coordenadas dos atlas); o hdloader com texhalf=1 cria cada
 * imagem ASTC com metade do tamanho e ajusta o envio dos dados.
 *
 * uso: pkgreduce <astcenc> <entrada.pkg> <saida.pkg> <pasta_temporaria> [-fast|-medium] [--metade] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static uint32_t le32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static void wbe32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void wle32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }

static size_t lz4_dec(const uint8_t *s, size_t n, uint8_t *o, size_t cap)
{
    size_t i = 0, w = 0;
    while (i < n) {
        unsigned t = s[i++]; size_t lit = t >> 4;
        if (lit == 15) { unsigned b; do { b = s[i++]; lit += b; } while (b == 255); }
        if (w + lit > cap) return 0;
        memcpy(o + w, s + i, lit); w += lit; i += lit;
        if (i >= n) break;
        size_t off = s[i] | s[i + 1] << 8; i += 2;
        size_t ml = t & 15;
        if (ml == 15) { unsigned b; do { b = s[i++]; ml += b; } while (b == 255); }
        ml += 4;
        if (!off || off > w || w + ml > cap) return 0;
        for (size_t k = 0; k < ml; k++) { o[w] = o[w - off]; w++; }
    }
    return w;
}

/* compressor LZ4 de bloco, guloso, tabela de hash de 4 bytes (formato padrao, lido pelo motor) */
static size_t lz4_enc(const uint8_t *s, size_t n, uint8_t *o)
{
    enum { HB = 16 };
    static uint32_t tab[1 << HB];
    memset(tab, 0xff, sizeof tab);
    size_t i = 0, anchor = 0, w = 0;
    const size_t mflimit = n > 12 ? n - 12 : 0;
#define PUTLEN(x) do { size_t _l = (x); while (_l >= 255) { o[w++] = 255; _l -= 255; } o[w++] = (uint8_t)_l; } while (0)
    while (i < mflimit) {
        uint32_t seq; memcpy(&seq, s + i, 4);
        uint32_t h = (seq * 2654435761u) >> (32 - HB);
        uint32_t ref = tab[h]; tab[h] = (uint32_t)i;
        uint32_t rs;
        if (ref != 0xffffffffu && i - ref < 65536 && (memcpy(&rs, s + ref, 4), rs == seq)) {
            size_t ml = 4;
            while (i + ml < n - 5 && s[ref + ml] == s[i + ml]) ml++;
            size_t lit = i - anchor;
            uint8_t *tok = o + w++;
            *tok = (uint8_t)((lit >= 15 ? 15 : lit) << 4);
            if (lit >= 15) PUTLEN(lit - 15);
            memcpy(o + w, s + anchor, lit); w += lit;
            size_t off = i - ref; o[w++] = off & 255; o[w++] = off >> 8;
            size_t mlc = ml - 4;
            *tok |= (uint8_t)(mlc >= 15 ? 15 : mlc);
            if (mlc >= 15) PUTLEN(mlc - 15);
            i += ml; anchor = i;
        } else i++;
    }
    size_t lit = n - anchor;
    uint8_t *tok = o + w++;
    *tok = (uint8_t)((lit >= 15 ? 15 : lit) << 4);
    if (lit >= 15) PUTLEN(lit - 15);
    memcpy(o + w, s + anchor, lit); w += lit;
    return w;
}

static uint8_t *readall(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END); *n = ftell(f); fseek(f, 0, SEEK_SET);
    uint8_t *d = malloc(*n ? *n : 1);
    if (fread(d, 1, *n, f) != *n) { fclose(f); free(d); return NULL; }
    fclose(f);
    return d;
}

static const char *ASTCENC, *TMP, *QUAL;
static long long g_before, g_after; static int g_conv, g_kept;

/* metade: le um KTX RGBA8 (saida do astcenc -dl), reduz cada lado pela metade (media 2x2 ponderada pelo
 * alfa, para as bordas transparentes nao escurecerem) e grava outro KTX */
static int ktx_half(const char *in, const char *out, uint32_t *nw, uint32_t *nh)
{
    size_t n; uint8_t *k = readall(in, &n);
    if (!k || n < 68) { free(k); return -1; }
    uint32_t glFormat = le32(k + 24), w = le32(k + 36), h = le32(k + 40), kv = le32(k + 60);
    /* RGBA, RGB, ou luminancia (RED) / luminancia+alfa (RG): o astcenc grava so os canais que a textura usa */
    int comp = glFormat == 0x1908 ? 4 : glFormat == 0x1907 ? 3 : (glFormat == 0x8227 || glFormat == 0x190A) ? 2 : (glFormat == 0x1903 || glFormat == 0x1909) ? 1 : 0;
    size_t off = 64 + kv;
    if (!comp || off + 4 > n) { free(k); return -1; }
    uint32_t isz = le32(k + off); const uint8_t *px = k + off + 4;
    size_t stride = ((size_t)w * comp + 3) & ~(size_t)3;
    if (off + 4 + (size_t)stride * h > n || isz < stride * h) { free(k); return -1; }
    uint32_t W = (w + 1) / 2, H = (h + 1) / 2;
    size_t ostride = (size_t)W * 4;
    uint8_t *o = malloc(64 + 4 + ostride * H);
    memset(o, 0, 64);
    memcpy(o, k, 64);
    wle32(o + 16, 0x1401); wle32(o + 20, 1); wle32(o + 24, 0x1908); wle32(o + 28, 0x8058); wle32(o + 32, 0x1908);
    wle32(o + 36, W); wle32(o + 40, H); wle32(o + 44, 0); wle32(o + 48, 0); wle32(o + 52, 1); wle32(o + 56, 1); wle32(o + 60, 0);
    wle32(o + 64, (uint32_t)(ostride * H));
    uint8_t *d = o + 68;
    for (uint32_t y = 0; y < H; y++)
        for (uint32_t x = 0; x < W; x++) {
            uint32_t sr = 0, sg = 0, sb = 0, sa = 0, pr = 0, pg = 0, pb = 0;
            for (int dy = 0; dy < 2; dy++)
                for (int dx = 0; dx < 2; dx++) {
                    uint32_t sx = 2 * x + dx, sy = 2 * y + dy;
                    if (sx >= w) sx = w - 1;
                    if (sy >= h) sy = h - 1;
                    const uint8_t *p = px + sy * stride + (size_t)sx * comp;
                    uint32_t r = p[0], g = comp >= 3 ? p[1] : p[0], bl = comp >= 3 ? p[2] : p[0];
                    uint32_t a = comp == 4 ? p[3] : comp == 2 ? p[1] : 255;
                    sr += r; sg += g; sb += bl; sa += a;
                    pr += r * a; pg += g * a; pb += bl * a;
                }
            uint8_t *q = d + y * ostride + x * 4;
            if (sa) { q[0] = (uint8_t)((pr + sa / 2) / sa); q[1] = (uint8_t)((pg + sa / 2) / sa); q[2] = (uint8_t)((pb + sa / 2) / sa); }
            else { q[0] = (uint8_t)(sr / 4); q[1] = (uint8_t)(sg / 4); q[2] = (uint8_t)(sb / 4); }
            q[3] = (uint8_t)((sa + 2) / 4);
        }
    free(k);
    FILE *f = fopen(out, "wb");
    if (!f) { free(o); return -1; }
    fwrite(o, 1, 68 + ostride * H, f); fclose(f); free(o);
    *nw = W; *nh = H;
    return 0;
}

/* recodifica dados ASTC (bw x bh) de w x h no bloco ob x ob; com metade, cada lado cai pela metade.
 * Devolve buffer novo e tamanho */
static int g_half, g_seis;
static uint8_t *reencode(const uint8_t *data, uint32_t len, int bw, int bh, uint32_t w, uint32_t h, int ob, uint32_t *outlen)
{
    char a[512], img[512], img2[512], b[512], cmd[2048];
    snprintf(a, sizeof a, "%s/in.astc", TMP); snprintf(img, sizeof img, "%s/tex.ktx", TMP);
    snprintf(img2, sizeof img2, "%s/half.ktx", TMP); snprintf(b, sizeof b, "%s/out.astc", TMP);
    uint8_t hdr[16] = {0x13, 0xAB, 0xA1, 0x5C, (uint8_t)bw, (uint8_t)bh, 1,
                       (uint8_t)w, (uint8_t)(w >> 8), (uint8_t)(w >> 16), (uint8_t)h, (uint8_t)(h >> 8), (uint8_t)(h >> 16), 1, 0, 0};
    FILE *f = fopen(a, "wb");
    if (!f) return NULL;
    fwrite(hdr, 1, 16, f); fwrite(data, 1, len, f); fclose(f);
    snprintf(cmd, sizeof cmd, "'%s' -dl '%s' '%s' -silent >/dev/null 2>&1", ASTCENC, a, img);
    if (system(cmd) != 0) return NULL;
    uint32_t tw = w, th = h;
    const char *src = img;
    if (g_half) { if (ktx_half(img, img2, &tw, &th)) return NULL; src = img2; }
    snprintf(cmd, sizeof cmd, "'%s' -cl '%s' '%s' %dx%d %s -silent >/dev/null 2>&1", ASTCENC, src, b, ob, ob, QUAL);
    if (system(cmd) != 0) return NULL;
    size_t n; uint8_t *o = readall(b, &n);
    if (!o || n < 16) { free(o); return NULL; }
    uint32_t expect = ((tw + ob - 1) / ob) * ((th + ob - 1) / ob) * 16;
    if (n - 16 != expect) { free(o); return NULL; }
    memmove(o, o + 16, n - 16);
    *outlen = (uint32_t)(n - 16);
    return o;
}

int main(int argc, char **argv)
{
    if (argc < 5) { fprintf(stderr, "uso: pkgreduce <astcenc> <in.pkg> <out.pkg> <tmp> [-fast|-medium] [--metade]\n"); return 2; }
    ASTCENC = argv[1]; TMP = argv[4]; QUAL = argc > 5 ? argv[5] : "-fast";
    g_half = argc > 6 && !strcmp(argv[6], "--metade");
    g_seis = argc > 6 && !strcmp(argv[6], "--6x6");   /* meio-termo: so as 5x5 viram 6x6 */
    size_t n; uint8_t *d = readall(argv[2], &n);
    if (!d || n < 4) { fprintf(stderr, "nao li %s\n", argv[2]); return 1; }
    uint32_t ver = be32(d);
    if (ver != 0x20000007u) { fprintf(stderr, "%s: versao %08x inesperada\n", argv[2], ver); return 1; }
    FILE *out = fopen(argv[3], "wb");
    if (!out) { perror(argv[3]); return 1; }
    uint8_t vb[4]; wbe32(vb, ver); fwrite(vb, 1, 4, out);
    const size_t CAP = 48u << 20;
    uint8_t *chunk = malloc(CAP), *nchunk = malloc(CAP), *comp = malloc(CAP + CAP / 255 + 64);
    size_t i = 4;
    while (i + 5 <= n) {
        int flag = d[i]; uint32_t len = be32(d + i + 1); i += 5;
        size_t un = flag ? lz4_dec(d + i, len, chunk, CAP) : (memcpy(chunk, d + i, len), len);
        i += len;
        if (!un) { fprintf(stderr, "%s: LZ4 falhou\n", argv[2]); return 1; }
        size_t p = 0, w = 0;
        while (p < un) {
            int t = chunk[p];
            if (t == 0xAD || t == 0xAA) {
                size_t st = p++;
                uint32_t sl = 0; int sh = 0; unsigned b;
                do { b = chunk[p++]; sl |= (b & 0x7f) << sh; sh += 7; } while (b & 0x80);
                p += sl;
                size_t namehdr = p - st;                     /* tag + varint + nome */
                uint32_t size = be32(chunk + p); p += 4;
                const uint8_t *x = chunk + p;
                uint32_t fmt = le32(x + 10), tw = le32(x + 14), th = le32(x + 18), mips = le32(x + 22), ds = le32(x + 26);
                int bw = fmt == 32 ? 5 : (fmt == 33 && !g_seis) ? 6 : (fmt == 34 && g_half) ? 8 : 0;
                int ob = g_half ? bw : g_seis ? 6 : 8;   /* metade: mantem o bloco (a reducao ja e de 4x); --6x6: 5x5 -> 6x6; senao 8x8 */
                uint32_t nl = 0; uint8_t *nd = NULL;
                if (t == 0xAD && bw && mips == 1 && size == 30 + ds && memcmp(x, "XNB", 3) == 0)
                    nd = reencode(x + 30, ds, bw, bw, tw, th, ob, &nl);
                if (nd) {
                    memcpy(nchunk + w, chunk + st, namehdr); w += namehdr;
                    wbe32(nchunk + w, 30 + nl); w += 4;
                    memcpy(nchunk + w, x, 6); wle32(nchunk + w + 6, 30 + nl);
                    wle32(nchunk + w + 10, g_half ? fmt : g_seis ? 33 : 34); wle32(nchunk + w + 14, tw);   /* metade: largura e altura originais */ wle32(nchunk + w + 18, th);
                    wle32(nchunk + w + 22, 1); wle32(nchunk + w + 26, nl);
                    memcpy(nchunk + w + 30, nd, nl); w += 30 + nl;
                    g_before += ds; g_after += nl; g_conv++;
                    free(nd);
                } else {
                    if (g_half && bw && mips == 1) {   /* metade: o hdloader reduz toda imagem ASTC; nenhuma pode ficar inteira */
                        fprintf(stderr, "%s: %.*s nao convertida\n", argv[2], (int)sl, (const char *)chunk + st + (namehdr - sl));
                        return 1;
                    }
                    if (bw && mips == 1 && !g_seis) fprintf(stderr, "  aviso: %.*s nao convertida, mantida\n", (int)sl, (const char *)chunk + st + (namehdr - sl));
                    memcpy(nchunk + w, chunk + st, namehdr + 4 + size); w += namehdr + 4 + size;
                    g_kept++;
                }
                p += size;
            } else if (t == 0xBE || t == 0xFF) {
                nchunk[w++] = (uint8_t)t; p++;
                if (t == 0xBE) break;                       /* resto do bloco e preenchimento */
                break;
            } else { fprintf(stderr, "%s: entrada 0x%02x desconhecida\n", argv[2], t); return 1; }
        }
        size_t cl = lz4_enc(nchunk, w, comp);
        uint8_t h[5] = {1}; wbe32(h + 1, (uint32_t)cl);
        fwrite(h, 1, 5, out); fwrite(comp, 1, cl, out);
    }
    fclose(out);
    printf("%s: %d texturas convertidas (%.1f -> %.1f MB), %d mantidas\n", argv[2], g_conv, g_before / 1e6, g_after / 1e6, g_kept);
    return 0;
}
