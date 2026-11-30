import os
SRC = os.path.expanduser("~/nsmbw/base-vgx/third_party/vgx/src")

def edit(name, old, new):
    p = os.path.join(SRC, name)
    s = open(p).read()
    if new in s:
        print(name, "ja aplicado")
        return
    assert s.count(old) == 1, (name, old[:60], s.count(old))
    open(p, "w").write(s.replace(old, new, 1))
    print(name, "ok")

# 1) campo no comando
edit("vgx_cmd.h",
"""    uint32_t srcTex = 0;
    uint16_t srcTexW = 0, srcTexH = 0;
""",
"""    uint32_t srcTex = 0;
    uint16_t srcTexW = 0, srcTexH = 0;
    // NSMBW port: the destination lies inside a larger texture the cache holds (a tile atlas: animated coins and ? blocks are
    // copied into it every frame). Not 0: after the copy, its picture also goes into texture patchTex (patchTexW x patchTexH
    // guest texels) at patchX, patchY.
    uint32_t patchTex = 0;
    uint16_t patchX = 0, patchY = 0, patchTexW = 0, patchTexH = 0;
""")

# 2) busca no cache (fim do arquivo)
p = os.path.join(SRC, "vgx_texcache.cpp")
s = open(p).read()
if "FindPatchTarget" not in s:
    s += r'''
namespace vgx {
// NSMBW port: the texture of the cache an EFB copy to dest lands inside of (not at its start), and where in it, in texels.
// A GX texture is stored in blocks, one row of blocks after the other: a copy whose destination rows are as long as the
// texture's block rows writes a w x h rectangle of it. copyRowBytes: BP 0x4D (the copy's destination row) in bytes.
bool FindPatchTarget(const void* dest, uint32_t copyFmt, uint32_t w, uint32_t h, uint32_t copyRowBytes, uint32_t& texId, uint16_t& x,
                     uint16_t& y, uint16_t& texW, uint16_t& texH) {
    static const int kBw[16] = {8, 8, 8, 4, 4, 4, 4, 0, 8, 8, 4, 0, 0, 0, 8, 0};
    static const int kBh[16] = {8, 4, 4, 4, 4, 4, 4, 0, 8, 4, 4, 0, 0, 0, 8, 0};
    static const int kBb[16] = {32, 32, 32, 32, 32, 32, 64, 0, 32, 32, 32, 0, 0, 0, 32, 0};
    const uint8_t* d = static_cast<const uint8_t*>(dest);
    for (const auto& kv : g_cache) {
        const uint8_t* b = static_cast<const uint8_t*>(kv.first.data);
        if (!(d > b && d < b + kv.second.size) || !kv.second.texId) continue;
        const uint32_t fmt = kv.first.fmt & 0xFF, tw = kv.first.dims & 0xFFFF, th = kv.first.dims >> 16;
        if (fmt > 15 || !kBw[fmt] || (copyFmt & 0xF) != fmt) continue; // (another format: not a patch this code knows)
        const uint32_t bw = kBw[fmt], bh = kBh[fmt], bb = kBb[fmt];
        const uint32_t blocksPerRow = (tw + bw - 1) / bw;
        if (copyRowBytes != blocksPerRow * bb || w % bw || h % bh) continue;
        const uint32_t off = static_cast<uint32_t>(d - b);
        if (off % bb) continue;
        const uint32_t blk = off / bb;
        const uint32_t px = (blk % blocksPerRow) * bw, py = (blk / blocksPerRow) * bh;
        if (px + w > tw || py + h > th) continue;
        texId = kv.second.texId;
        x = static_cast<uint16_t>(px);
        y = static_cast<uint16_t>(py);
        texW = static_cast<uint16_t>(tw);
        texH = static_cast<uint16_t>(th);
        static int logged = 0;
        if (EnvInt("GXV_PATCHLOG", 0) && logged < 20) {
            ++logged;
            std::fprintf(stderr, "[vgx] patch: copy %ux%u into texture %u (%ux%u fmt 0x%X) at %u,%u\n", w, h, texId, tw, th, fmt, px, py);
        }
        return true;
    }
    return false;
}
} // namespace vgx
'''
    open(p, "w").write(s)
    print("vgx_texcache.cpp ok")

# 3) front end
edit("vgx_draw.cpp",
"""    c.texId = AcquireCopyTexture(dest, c.dstW, c.dstH, fmt);
""",
"""    c.texId = AcquireCopyTexture(dest, c.dstW, c.dstH, fmt);
    {   // NSMBW port: a copy into the middle of a larger texture (see CopyTexCmd::patchTex)
        bool FindPatchTarget(const void*, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t&, uint16_t&, uint16_t&, uint16_t&, uint16_t&);
        static const bool patches = EnvInt("GXV_PATCH", 1) != 0;
        const uint32_t rowBytes = (g.bp[0x4D] & 0x3FFu) * 32u;
        if (patches && !c.depth && fmt < 0x10 && rowBytes > static_cast<uint32_t>(c.dstW) * 4u)
            FindPatchTarget(dest, fmt, c.dstW, c.dstH, rowBytes, c.patchTex, c.patchX, c.patchY, c.patchTexW, c.patchTexH);
    }
""")

# 4) backend: o remendo depois do CopyTex, no executor principal
edit("vgx_backend_gl.cpp",
"""                CopyTex(copy);
                if (validCapture) RememberCrowd(copy);""",
"""                CopyTex(copy);
                if (copy.patchTex) PatchCopyInto(copy); // (NSMBW port: an animated tile into its atlas)
                if (validCapture) RememberCrowd(copy);""")

edit("vgx_backend_gl.cpp",
"""void CopyTex(const CopyTexCmd& c) {""",
"""// NSMBW port: the picture of copy c also goes into the texture it was copied into the middle of (CopyTexCmd::patchTex),
// with a framebuffer blit: the atlas has to be renderable (it is decoded to RGBA8 for the formats NSMBW patches).
void PatchCopyInto(const CopyTexCmd& c) {
    if (c.texId >= g_tex.size() || c.patchTex >= g_tex.size()) return;
    const Tex& s = g_tex[c.texId];
    const Tex& d = g_tex[c.patchTex];
    if (!s.id || !d.id || !s.w || !s.h || !c.patchTexW || !c.patchTexH) return;
    static GLuint fb[2] = {0, 0};
    if (!fb[0]) glGenFramebuffers(2, fb);
    GLint prevRead = 0, prevDraw = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prevRead);
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevDraw);
    const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fb[0]);
    glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s.id, 0);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fb[1]);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, d.id, 0);
    const bool ok = glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE &&
                    glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (ok) {
        if (scissor) glDisable(GL_SCISSOR_TEST);
        // (the destination at the texture's own size, which may differ from the guest's: replacements, scaling)
        const int x0 = c.patchX * d.w / c.patchTexW, y0 = c.patchY * d.h / c.patchTexH;
        const int x1 = (c.patchX + c.dstW) * d.w / c.patchTexW, y1 = (c.patchY + c.dstH) * d.h / c.patchTexH;
        glBlitFramebuffer(0, 0, s.w, s.h, x0, y0, x1, y1, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        if (scissor) glEnable(GL_SCISSOR_TEST);
    } else {
        static bool logged = false;
        if (!logged) { logged = true; std::fprintf(stderr, "[vgx] patch: texture %u is not renderable: animated tiles stay still\\n", c.patchTex); }
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(prevRead));
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(prevDraw));
}

void CopyTex(const CopyTexCmd& c) {""")
