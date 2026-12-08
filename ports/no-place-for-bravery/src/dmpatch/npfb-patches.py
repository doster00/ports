#!/usr/bin/env python3
"""Patches do No Place for Bravery sobre o checkout do DroidPlay (idempotente). Uso: npfb-patches.py <droidplay-core>

1. hle_time.c: x18 refeito depois de localtime/localtime_r/LOG nos HLE de hora. NPFB 1.0.3 no R36S (08/12/2026): logo após
   "ToCalendarTime: first conversion" o jogo caía em sdk+0xe2d64c (leitura de slot por x18) com x18=0x7d: a glibc não é
   compilada com -ffixed-x18 e usou x18 como temporário. Mesmo mal do Torchlight II (port-knowledge/entries/droidplay-linux-armadilhas.md).
"""
import sys, pathlib

root = pathlib.Path(sys.argv[1])


def texhalf():
    """2. gfx_vk.c: DM_TEX_HALF_MIN=<texels> (0/ausente = desligado), DM_TEX_SHIFT=<1|2>. Textura empacotada (layout de arquivo: atlas do jogo,
    nunca alvo de render), 2D, 1 nível, 1 camada, RGBA8/RGBA8_SRGB/R8/RG8 (BC decodificado na CPU vira RGBA8), com w*h >= limite:
    a imagem Vulkan fica com w>>s x h>>s e o envio desembaralha em tamanho cheio e tira a média de blocos 2^s x 2^s na CPU.
    As coordenadas de amostragem são normalizadas, então o desenho não muda; só cai a resolução da textura.
    R36S (895 MB) com a tela de 640x480: a arte de 1080p não perde nada visível e a GPU guarda 1/4 (s=1)."""
    p = root / 'dm/android/gfx_vk.c'
    s = p.read_text()
    if 'npfb-texhalf' in s:
        print('ja aplicado: gfx_vk.c texhalf'); return
    reps = [
        ('    uint8_t ds_copied;   // a depth image',
         '    uint8_t hs;   // npfb-texhalf: dimensions shifted right by hs (DM_TEX_HALF_MIN)\n    uint8_t ds_copied;   // a depth image'),
        ('    v->layers = tex_layers(&t->d); v->levels = t->d.levels ? t->d.levels : 1;\n',
         '    v->layers = tex_layers(&t->d); v->levels = t->d.levels ? t->d.levels : 1;\n'
         '    { static long hmin = -1; static int hsh = 1; if (hmin < 0) { const char *e = getenv("DM_TEX_HALF_MIN"), *e2 = getenv("DM_TEX_SHIFT"); hmin = e ? atol(e) : 0; if (e2) hsh = atoi(e2); if (hsh < 1 || hsh > 3) hsh = 1;\n'
         '        if (hmin > 0) LOG("[npfb] DM_TEX_HALF_MIN=%ld: packaged RGBA8/R8/RG8 textures of that many texels and more held at 1/%d of each side", hmin, 1 << hsh); }\n'
         '      if (hmin > 0 && !rows && v->type == VK_IMAGE_TYPE_2D && v->layers == 1 && v->levels == 1 && t->d.samples <= 1 && t->mem && t->has_layout && !is_linear(t)\n'
         '          && (f == VK_FORMAT_R8G8B8A8_UNORM || f == VK_FORMAT_R8G8B8A8_SRGB || f == VK_FORMAT_R8_UNORM || f == VK_FORMAT_R8G8_UNORM) && !v->rbx\n'
         '          && (uint64_t)v->w * v->h >= (uint64_t)hmin && (v->w >> hsh) && (v->h >> hsh)) {\n'
         '          v->hs = (uint8_t)hsh; v->w >>= hsh; v->h >>= hsh;\n'
         '          static int n; if (n++ < 40) LOG("[npfb] texhalf ser=%llu %ux%u -> %ux%u vk=%d conv=%d", (unsigned long long)t->serial, t->d.width, t->d.height, v->w, v->h, f, conv); } }\n'),
        ('        for (unsigned y = 0; y < v->layers; y++) {\n            size_t out = v->conv ? (size_t)w * v->px * h * z : pitch * rows * z;\n',
         '        for (unsigned y = 0; y < v->layers; y++) {\n            size_t out = v->conv ? (size_t)w * v->px * h * z : pitch * rows * z;\n'
         '            if (v->hs) {   // npfb-texhalf: full size into tmp, 2^hs x 2^hs box average into the staging slice\n'
         '                uint32_t fw = t->d.width, fh = t->d.height, k = 1u << v->hs; size_t fpitch = (size_t)((fw + bw - 1) / bw) * bpb, frows = (fh + bh - 1) / bh;\n'
         '                uint8_t *full = malloc(fpitch * frows), *dec = NULL; if (!full) { free(tmp); free(sp); return 0; }\n'
         '                if (nvn_deswizzle(&t->d, 0, 0, src, full, fpitch)) { RED_ONCE(21, "deswizzle failed format %#x target %d", t->d.format, t->d.target); free(full); free(tmp); free(sp); return 0; }\n'
         '                int bpp = v->conv ? v->px : bpb; const uint8_t *img = full; size_t ipitch = fpitch;\n'
         '                if (v->conv) { dec = malloc((size_t)fw * fh * v->px); if (!dec) { free(full); free(tmp); free(sp); return 0; }\n'
         '                    bc_decode(v->conv, full, fpitch, fw, fh, dec, (size_t)fw * v->px, v->px); img = dec; ipitch = (size_t)fw * v->px; }\n'
         '                uint8_t *dst = s.p + off; size_t dpitch = (size_t)w * bpp;\n'
         '                for (uint32_t yy = 0; yy < h; yy++) for (uint32_t xx = 0; xx < w; xx++) for (int c = 0; c < bpp; c++) {\n'
         '                    unsigned acc = 0; for (uint32_t j = 0; j < k; j++) { const uint8_t *row = img + (size_t)(yy * k + j) * ipitch + (size_t)xx * k * bpp + c; for (uint32_t i = 0; i < k; i++) acc += row[(size_t)i * bpp]; }\n'
         '                    dst[(size_t)yy * dpitch + (size_t)xx * bpp + c] = (uint8_t)((acc + k * k / 2) / (k * k)); }\n'
         '                free(full); free(dec);\n'
         '                VkBufferImageCopy r = {.bufferOffset = s.off + off, .imageSubresource = {v->aspect, 0, 0, 1}, .imageExtent = {w, h, 1}};\n'
         '                vkCmdCopyBufferToImage(c, s.b, v->img, VK_IMAGE_LAYOUT_GENERAL, 1, &r);\n'
         '                off += (size_t)w * bpp * h; continue;\n'
         '            }\n'),
    ]
    for a, b in reps:
        assert s.count(a) == 1, a[:70]
        s = s.replace(a, b)
    p.write_text(s)
    print('aplicado: gfx_vk.c texhalf')


def texdrop():
    """3. gfx_vk.c + gfx_vk_evict.inc (08/12/2026, NPFB no R36S: heap do guest ~585 MB, quase tudo cópia de textura RGBA32 que o Unity
    escreve pela CPU no pool NVN e nunca lê de volta, m_IsReadable=0):
    - o corte do bloco 2 vale também para texturas tomadas do storage no primeiro uso (g_npfb_pkg), fora dos tamanhos de tela;
    - DM_TEX_DROP=1: depois do primeiro envio de uma textura empacotada/tomada de DM_TEX_DROP_MIN bytes ou mais (padrão 256 KiB),
      MADV_DONTNEED nas páginas inteiras dentro do storage (as das pontas ficam, edges_clean as compara). Uma escrita nova ainda
      falha na proteção do nvn_dirty e reenvia; a imagem marcada nunca é despejada (ev_clean), porque o storage não a refaz."""
    p = root / 'dm/android/gfx_vk.c'
    s = p.read_text()
    if 'npfb-texdrop' in s:
        print('ja aplicado: gfx_vk.c texdrop'); return
    reps = [
        ('    uint8_t hs;   // npfb-texhalf',
         '    uint8_t dropped;   // npfb-texdrop: its guest pages given back after the upload (never evicted)\n    uint8_t hs;   // npfb-texhalf'),
        ('static vtex *vt_create(const tex_t *t) {\n',
         'static int g_npfb_pkg;   // npfb-texdrop: vt_get_ is making a texture uploaded from guest memory (packaged or taken at first use)\n'
         'static vtex *vt_create(const tex_t *t) {\n'),
        ('t->mem && t->has_layout && !is_linear(t)\n',
         't->mem && (t->has_layout || g_npfb_pkg) && !is_linear(t)\n'
         '          && !((v->w == 1920 && v->h == 1080) || (v->w == 1280 && v->h == 720) || (v->w == 640 && v->h == 360) || (v->w == 960 && v->h == 540))\n'),
        ('    if (!(v = vt_create(t))) return NULL;\n    v->used = atomic_load(&g_fence); ev_made(v);\n',
         '    g_npfb_pkg = pkg; v = vt_create(t); g_npfb_pkg = 0;\n    if (!v) return NULL;\n    v->used = atomic_load(&g_fence); ev_made(v);\n'),
        ('        if (vt_upload(v, t, 1)) { g_pkg_uploads++; if (!v->sparse) edges_take(v, t); }\n        if (v->sparse) g_sp_ns',
         '        if (vt_upload(v, t, 1)) { g_pkg_uploads++; if (!v->sparse) edges_take(v, t);\n'
         '            static long dmin = -2; if (dmin == -2) { const char *e = getenv("DM_TEX_DROP"), *m = getenv("DM_TEX_DROP_MIN"); dmin = e && *e == \'1\' ? (m ? atol(m) : 262144) : -1;\n'
         '                if (dmin >= 0) LOG("[npfb] DM_TEX_DROP: guest pages of uploaded textures of %ld bytes and more given back (MADV_DONTNEED)", dmin); }\n'
         '            if (dmin >= 0 && !v->sparse && t->d.target != NVN_TEXTURE_TARGET_BUFFER && v->aspect == VK_IMAGE_ASPECT_COLOR_BIT && t->L.size >= (uint64_t)dmin) {\n'
         '                uintptr_t a = ((uintptr_t)t->mem + 4095) & ~(uintptr_t)4095, b = ((uintptr_t)t->mem + t->L.size) & ~(uintptr_t)4095;\n'
         '                if (b > a && !madvise((void *)a, b - a, MADV_DONTNEED)) { v->dropped = 1; static uint64_t nd, bytes; nd++; bytes += b - a;\n'
         '                    if (nd <= 12 || !(nd % 50)) LOG("[npfb] texdrop ser=%llu %ux%u fmt %#x: %.1f MB of guest pages given back (%llu textures, %.0f MB so far)", (unsigned long long)t->serial, t->d.width, t->d.height, t->d.format, (b - a) / 1048576.0, (unsigned long long)nd, bytes / 1048576.0); } } }\n'
         '        if (v->sparse) g_sp_ns'),
    ]
    for a, b in reps:
        assert s.count(a) == 1, a[:70]
        s = s.replace(a, b)
    if '#include <sys/mman.h>' not in s:
        s = '#include <sys/mman.h>\n' + s
    p.write_text(s)
    e = root / 'dm/android/gfx_vk_evict.inc'
    es = e.read_text()
    a = 'static int ev_clean(const vtex *v, uint64_t now, uint64_t age) { return v->img && ie_clean('
    assert es.count(a) == 1
    e.write_text(es.replace(a, 'static int ev_clean(const vtex *v, uint64_t now, uint64_t age) { return v->img && !v->dropped /* npfb-texdrop */ && ie_clean('))
    print('aplicado: gfx_vk.c texdrop')


texhalf()
texdrop()
p = root / 'dm/host/hle_time.c'
s = p.read_text()
MARK = '/* npfb-x18 */'
if MARK in s:
    print('ja aplicado: hle_time.c')
    sys.exit(0)
reps = [
    ('              ai->dst = tm.tm_isdst > 0; ai->offset = (int32_t)tm.tm_gmtoff; }\n    return RES_OK;',
     '              ai->dst = tm.tm_isdst > 0; ai->offset = (int32_t)tm.tm_gmtoff; }\n    dm_slots_thread_init(); ' + MARK + '\n    return RES_OK;'),
    ('void *rule, const char *name) { (void)rule; LOG("time::LoadTimeZoneRule %.36s (host time zone used instead)", name ? name : "?"); return RES_OK; }',
     'void *rule, const char *name) { (void)rule; LOG("time::LoadTimeZoneRule %.36s (host time zone used instead)", name ? name : "?"); dm_slots_thread_init(); return RES_OK; }'),
    ('{ time_t v = (time_t)*t; return localtime(&v); }',
     '{ time_t v = (time_t)*t; struct tm *r = localtime(&v); dm_slots_thread_init(); return r; }'),
    ('{ time_t v = (time_t)*t; return localtime_r(&v, out); }',
     '{ time_t v = (time_t)*t; struct tm *r = localtime_r(&v, out); dm_slots_thread_init(); return r; }'),
]
for a, b in reps:
    assert s.count(a) == 1, a[:60]
    s = s.replace(a, b)
if '#include "dm.h"' not in s:
    s = '#include "dm.h"\n' + s
p.write_text(s)
print('aplicado: hle_time.c (x18 depois de localtime/LOG)')
