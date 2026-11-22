// ===== hd.cfg wsi=fake: for a Vulkan 1.0 driver with no window system (the R36S' Mali-G31 blob) =====
// libhades.so wants Vulkan 1.1, VK_KHR_surface/swapchain and an Android surface. Here:
//  - Vulkan 1.1 on 1.0: the device says 1.1; the instance asks the driver for 1.0; the five 1.1 entry
//    points VMA looks up (Get{Buffer,Image}MemoryRequirements2, Bind{Buffer,Image}Memory2,
//    GetPhysicalDeviceMemoryProperties2) are done with their 1.0 counterparts.
//  - surface and swapchain are ours: the swapchain images are plain images in device memory; acquire
//    and present are empty submits that signal/consume the game's semaphores (stage 1: frames are
//    dropped after the GPU is done with them; hd_fake_present_hook may show them).
//  - VK_IMAGE_LAYOUT_PRESENT_SRC_KHR means nothing to such a driver: barriers and render passes get
//    TRANSFER_SRC_OPTIMAL instead.
#include <mutex>
#include <algorithm>

int hd_fake_wsi = 0;
int hd_fake_display = 1;   // hd.cfg show=0: frames are dropped (stage 1, for measuring without the display)
void (*hd_fake_present_hook)(void *device, void *queue, uint64_t image, uint32_t w, uint32_t h, int32_t format) = nullptr;

static std::mutex g_qmu;   // the queue is ours too now: every submit goes through this lock
static void *g_device, *g_queue, *g_phys;
static void *L(const char *n) { static void *lib = dlopen("libvulkan.so.1", RTLD_NOW); return lib ? dlsym(lib, n) : NULL; }
#define REAL(type, name) static auto r_##name = (type)L(#name)

enum { LAYOUT_PRESENT = 1000001002, LAYOUT_TRANSFER_SRC = 6 };

struct FakeSwap {
    uint32_t w, h, n, next; int32_t format; uint64_t img[4], mem[4]; uint64_t fence;
    // stage 2 (shown on screen): per image a host-visible buffer, a recorded copy into it and its fence
    uint64_t pool, buf[4], bmem[4], cfence[4]; void *cb[4], *map[4];
    bool pending[4], coherent; int last;   // last: image whose copy was submitted most recently (-1: none)
};
static uint32_t g_qfam;

// ---- 1.1 on 1.0
static ABI_ATTR void f_GetPhysicalDeviceProperties(void *phys, uint8_t *p)
{
    REAL(void (*)(void *, void *), vkGetPhysicalDeviceProperties);
    r_vkGetPhysicalDeviceProperties(phys, p);
    uint32_t *api = (uint32_t *)p;   // apiVersion is the first member
    if ((*api >> 22) == 1 && ((*api >> 12) & 0x3ff) < 1) *api = (1u << 22) | (1u << 12) | (*api & 0xfff);
}
static ABI_ATTR void f_GetPhysicalDeviceMemoryProperties2(void *phys, uint8_t *p2)
{
    REAL(void (*)(void *, void *), vkGetPhysicalDeviceMemoryProperties);
    r_vkGetPhysicalDeviceMemoryProperties(phys, p2 + 16);
}
struct Chain { int32_t sType; int32_t pad; Chain *pNext; };
static void dedicated_no(void *req2)
{
    for (Chain *c = ((Chain *)req2)->pNext; c; c = c->pNext)
        if (c->sType == 1000127000) { uint32_t *b = (uint32_t *)((uint8_t *)c + 16); b[0] = 0; b[1] = 0; }   // VkMemoryDedicatedRequirements
}
static ABI_ATTR void f_GetBufferMemoryRequirements2(void *dev, const uint8_t *info, uint8_t *req2)
{
    REAL(void (*)(void *, uint64_t, void *), vkGetBufferMemoryRequirements);
    r_vkGetBufferMemoryRequirements(dev, *(const uint64_t *)(info + 16), req2 + 16);
    dedicated_no(req2);
}
static ABI_ATTR void f_GetImageMemoryRequirements2(void *dev, const uint8_t *info, uint8_t *req2)
{
    REAL(void (*)(void *, uint64_t, void *), vkGetImageMemoryRequirements);
    r_vkGetImageMemoryRequirements(dev, *(const uint64_t *)(info + 16), req2 + 16);
    dedicated_no(req2);
}
static ABI_ATTR VkResult f_BindBufferMemory2(void *dev, uint32_t n, const uint8_t *infos)
{
    REAL(VkResult (*)(void *, uint64_t, uint64_t, uint64_t), vkBindBufferMemory);
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *b = infos + i * 40;   // sType, pNext, buffer, memory, memoryOffset
        VkResult r = r_vkBindBufferMemory(dev, *(const uint64_t *)(b + 16), *(const uint64_t *)(b + 24), *(const uint64_t *)(b + 32));
        if (r) return r;
    }
    return 0;
}
static ABI_ATTR VkResult f_BindImageMemory2(void *dev, uint32_t n, const uint8_t *infos)
{
    REAL(VkResult (*)(void *, uint64_t, uint64_t, uint64_t), vkBindImageMemory);
    for (uint32_t i = 0; i < n; i++) {
        const uint8_t *b = infos + i * 40;
        VkResult r = r_vkBindImageMemory(dev, *(const uint64_t *)(b + 16), *(const uint64_t *)(b + 24), *(const uint64_t *)(b + 32));
        if (r) return r;
    }
    return 0;
}

// ---- queue (locked)
static ABI_ATTR VkResult f_QueueSubmit(void *q, uint32_t n, const void *submits, uint64_t fence)
{
    REAL(VkResult (*)(void *, uint32_t, const void *, uint64_t), vkQueueSubmit);
    std::lock_guard<std::mutex> g(g_qmu);
    return r_vkQueueSubmit(q, n, submits, fence);
}
static ABI_ATTR VkResult f_QueueWaitIdle(void *q)
{
    REAL(VkResult (*)(void *), vkQueueWaitIdle);
    std::lock_guard<std::mutex> g(g_qmu);
    return r_vkQueueWaitIdle(q);
}
static ABI_ATTR void f_GetDeviceQueue(void *dev, uint32_t fam, uint32_t idx, void **q)
{
    REAL(void (*)(void *, uint32_t, uint32_t, void **), vkGetDeviceQueue);
    r_vkGetDeviceQueue(dev, fam, idx, q);
    HD_LOG("RD_QUEUE family %u index %u -> %p", fam, idx, *q);
    if (*q) { g_queue = *q; g_device = dev; g_qfam = fam; }
}

// ---- layouts
static ABI_ATTR void f_CmdPipelineBarrier(void *cb, uint32_t src, uint32_t dst, uint32_t dep, uint32_t nm, const void *m,
                                          uint32_t nb, const void *b, uint32_t ni, const uint8_t *img)
{
    REAL(void (*)(void *, uint32_t, uint32_t, uint32_t, uint32_t, const void *, uint32_t, const void *, uint32_t, const void *), vkCmdPipelineBarrier);
    bool any = false;
    for (uint32_t i = 0; i < ni && !any; i++) {
        const int32_t *l = (const int32_t *)(img + i * 72 + 24);
        if (l[0] == LAYOUT_PRESENT || l[1] == LAYOUT_PRESENT) any = true;
    }
    if (!any) { r_vkCmdPipelineBarrier(cb, src, dst, dep, nm, m, nb, b, ni, img); return; }
    std::vector<uint8_t> c(img, img + ni * 72);
    for (uint32_t i = 0; i < ni; i++) {
        int32_t *l = (int32_t *)(c.data() + i * 72 + 24);
        if (l[0] == LAYOUT_PRESENT) l[0] = LAYOUT_TRANSFER_SRC;
        if (l[1] == LAYOUT_PRESENT) l[1] = LAYOUT_TRANSFER_SRC;
    }
    r_vkCmdPipelineBarrier(cb, src, dst, dep, nm, m, nb, b, ni, c.data());
}
static ABI_ATTR VkResult f_CreateRenderPass(void *dev, const uint8_t *ci, const void *alloc, uint64_t *rp)
{
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkCreateRenderPass);
    uint32_t n = *(const uint32_t *)(ci + 20);
    const uint8_t *att = *(const uint8_t *const *)(ci + 24);
    std::vector<uint8_t> a(att, att + n * 36);
    for (uint32_t i = 0; i < n; i++) {
        int32_t *l = (int32_t *)(a.data() + i * 36 + 28);
        if (l[0] == LAYOUT_PRESENT) l[0] = LAYOUT_TRANSFER_SRC;
        if (l[1] == LAYOUT_PRESENT) l[1] = LAYOUT_TRANSFER_SRC;
    }
    uint8_t c[64]; memcpy(c, ci, 64);
    *(const uint8_t **)(c + 24) = a.data();
    return r_vkCreateRenderPass(dev, c, alloc, rp);
}

// ---- shaders: a 1.0 driver may refuse SPIR-V newer than 1.0; retry with the version word lowered
static ABI_ATTR VkResult f_CreateShaderModule(void *dev, const uint8_t *ci, const void *alloc, uint64_t *sm)
{
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkCreateShaderModule);
    VkResult r = r_vkCreateShaderModule(dev, ci, alloc, sm);
    size_t sz = *(const size_t *)(ci + 24);
    const uint32_t *code = *(const uint32_t *const *)(ci + 32);
    if (r == 0 || sz < 8 || code[1] <= 0x00010000) return r;
    static int said; if (said++ < 3) HD_LOG("VK: shader module refused (%d), SPIR-V 0x%x: retried as 1.0", r, code[1]);
    std::vector<uint32_t> c(code, code + sz / 4); c[1] = 0x00010000;
    uint8_t ci2[40]; memcpy(ci2, ci, 40); *(const uint32_t **)(ci2 + 32) = c.data();
    return r_vkCreateShaderModule(dev, ci2, alloc, sm);
}

// ---- surface
static ABI_ATTR VkResult f_CreateAndroidSurfaceKHR(void *, const void *, const void *, uint64_t *s)
{
    *s = 0x5E1F0001; int w, h; hd_drawable_size(&w, &h);
    HD_LOG("VK: fake surface, %dx%d", w, h);
    return 0;
}
static ABI_ATTR void f_DestroySurfaceKHR(void *, uint64_t, const void *) {}
static ABI_ATTR VkResult f_GetPhysicalDeviceSurfaceSupportKHR(void *, uint32_t, uint64_t, uint32_t *ok) { *ok = 1; return 0; }
static ABI_ATTR VkResult f_GetPhysicalDeviceSurfaceCapabilitiesKHR(void *, uint64_t, uint32_t *c)
{
    int w, h; hd_drawable_size(&w, &h);
    memset(c, 0, 52);
    c[0] = 2; c[1] = 3;                 // min/max image count
    c[2] = w; c[3] = h;                 // current extent
    c[4] = 1; c[5] = 1; c[6] = 4096; c[7] = 4096;
    c[8] = 1;                           // max array layers
    c[9] = 1; c[10] = 1;                // transforms: identity
    c[11] = 1;                          // composite alpha: opaque
    c[12] = 0x1 | 0x2 | 0x4 | 0x10;     // transfer src/dst, sampled, color attachment
    return 0;
}
static ABI_ATTR VkResult f_GetPhysicalDeviceSurfaceFormatsKHR(void *, uint64_t, uint32_t *n, int32_t *f)
{
    static const int32_t fmts[][2] = { { 44, 0 }, { 37, 0 } };   // B8G8R8A8_UNORM, R8G8B8A8_UNORM; sRGB nonlinear
    if (!f) { *n = 2; return 0; }
    uint32_t m = *n < 2 ? *n : 2;
    for (uint32_t i = 0; i < m; i++) { f[2 * i] = fmts[i][0]; f[2 * i + 1] = fmts[i][1]; }
    *n = m;
    return m < 2 ? 5 : 0;
}
static ABI_ATTR VkResult f_GetPhysicalDeviceSurfacePresentModesKHR(void *, uint64_t, uint32_t *n, int32_t *m)
{
    if (!m) { *n = 1; return 0; }
    if (*n < 1) return 5;
    m[0] = 2; *n = 1; return 0;   // FIFO
}

// ---- readback: the frame goes GPU -> host buffer -> hd_fake_show (main.cpp: SDL renderer on the display)
// One frame of delay: present N submits N's copy and shows N-1, whose copy is (nearly always) done, so
// the GPU keeps working on N while the CPU uploads N-1.
static void readback_free(FakeSwap *s, void *dev)
{
    REAL(void (*)(void *, uint64_t, const void *), vkDestroyBuffer);
    REAL(void (*)(void *, uint64_t, const void *), vkFreeMemory);
    REAL(void (*)(void *, uint64_t, const void *), vkDestroyFence);
    REAL(void (*)(void *, uint64_t, const void *), vkDestroyCommandPool);
    REAL(void (*)(void *, uint64_t), vkUnmapMemory);
    for (uint32_t i = 0; i < s->n; i++) {
        if (s->map[i]) r_vkUnmapMemory(dev, s->bmem[i]);
        if (s->buf[i]) r_vkDestroyBuffer(dev, s->buf[i], NULL);
        if (s->bmem[i]) r_vkFreeMemory(dev, s->bmem[i], NULL);
        if (s->cfence[i]) r_vkDestroyFence(dev, s->cfence[i], NULL);
        s->map[i] = NULL; s->buf[i] = s->bmem[i] = s->cfence[i] = 0;
    }
    if (s->pool) r_vkDestroyCommandPool(dev, s->pool, NULL);   // frees the command buffers too
    s->pool = 0;
}
static bool readback_init(FakeSwap *s, void *dev, const uint8_t *mp, uint32_t ntypes)
{
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkCreateBuffer);
    REAL(void (*)(void *, uint64_t, void *), vkGetBufferMemoryRequirements);
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkAllocateMemory);
    REAL(VkResult (*)(void *, uint64_t, uint64_t, uint64_t), vkBindBufferMemory);
    REAL(VkResult (*)(void *, uint64_t, uint64_t, uint64_t, uint32_t, void **), vkMapMemory);
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkCreateFence);
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkCreateCommandPool);
    REAL(VkResult (*)(void *, const void *, void **), vkAllocateCommandBuffers);
    REAL(VkResult (*)(void *, const void *), vkBeginCommandBuffer);
    REAL(VkResult (*)(void *), vkEndCommandBuffer);
    REAL(void (*)(void *, uint64_t, int32_t, uint64_t, uint32_t, const void *), vkCmdCopyImageToBuffer);
    REAL(void (*)(void *, uint32_t, uint32_t, uint32_t, uint32_t, const void *, uint32_t, const void *, uint32_t, const void *), vkCmdPipelineBarrier);
    uint64_t size = (uint64_t)s->w * s->h * 4;
    uint8_t pc[24] = {}; *(int32_t *)pc = 39; *(uint32_t *)(pc + 20) = g_qfam;   // VkCommandPoolCreateInfo
    if (r_vkCreateCommandPool(dev, pc, NULL, &s->pool)) { HD_LOG("VK: readback: no command pool"); return false; }
    uint8_t ca[32] = {}; *(int32_t *)ca = 40; *(uint64_t *)(ca + 16) = s->pool; *(uint32_t *)(ca + 28) = s->n;
    if (r_vkAllocateCommandBuffers(dev, ca, s->cb)) { HD_LOG("VK: readback: no command buffers"); readback_free(s, dev); return false; }
    const char *how = "";
    for (uint32_t i = 0; i < s->n; i++) {
        uint8_t bc[56] = {}; *(int32_t *)bc = 12; *(uint64_t *)(bc + 24) = size; *(uint32_t *)(bc + 32) = 0x2;   // transfer dst
        if (r_vkCreateBuffer(dev, bc, NULL, &s->buf[i])) { HD_LOG("VK: readback: vkCreateBuffer failed"); readback_free(s, dev); return false; }
        uint64_t req[3]; r_vkGetBufferMemoryRequirements(dev, s->buf[i], req);
        // prefer host-cached (the CPU reads every byte), then any host-visible type
        int type = -1; uint32_t flags = 0;
        for (int pass = 0; pass < 2 && type < 0; pass++)
            for (uint32_t t = 0; t < ntypes; t++) {
                uint32_t f = *(const uint32_t *)(mp + 4 + t * 8);
                if (!(req[2] >> t & 1) || !(f & 2)) continue;
                if (pass == 0 && !(f & 8)) continue;
                type = (int)t; flags = f; break;
            }
        if (type < 0) { HD_LOG("VK: readback: no host-visible memory"); readback_free(s, dev); return false; }
        s->coherent = flags & 4;
        how = (flags & 8) ? (flags & 4 ? "cached+coherent" : "cached") : "uncached";
        uint8_t ai[32] = {}; *(int32_t *)ai = 5; *(uint64_t *)(ai + 16) = req[0]; *(uint32_t *)(ai + 24) = (uint32_t)type;
        if (r_vkAllocateMemory(dev, ai, NULL, &s->bmem[i])) { HD_LOG("VK: readback: vkAllocateMemory failed"); readback_free(s, dev); return false; }
        r_vkBindBufferMemory(dev, s->buf[i], s->bmem[i], 0);
        if (r_vkMapMemory(dev, s->bmem[i], 0, ~0ull, 0, &s->map[i])) { HD_LOG("VK: readback: vkMapMemory failed"); readback_free(s, dev); return false; }
        uint8_t fc[24] = {}; *(int32_t *)fc = 8;
        r_vkCreateFence(dev, fc, NULL, &s->cfence[i]);
        // the recorded copy: image (TRANSFER_SRC_OPTIMAL, where the game's "present" barrier leaves it) -> buffer
        uint8_t bi[32] = {}; *(int32_t *)bi = 42;   // VkCommandBufferBeginInfo, reusable
        r_vkBeginCommandBuffer(s->cb[i], bi);
        uint8_t rg[56] = {};
        *(uint32_t *)(rg + 16) = 1;                  // aspect color
        *(uint32_t *)(rg + 28) = 1;                  // layer count
        *(uint32_t *)(rg + 44) = s->w; *(uint32_t *)(rg + 48) = s->h; *(uint32_t *)(rg + 52) = 1;
        r_vkCmdCopyImageToBuffer(s->cb[i], s->img[i], LAYOUT_TRANSFER_SRC, s->buf[i], 1, rg);
        uint8_t mb[24] = {}; *(int32_t *)mb = 46; *(uint32_t *)(mb + 16) = 0x1000; *(uint32_t *)(mb + 20) = 0x2000;   // transfer write -> host read
        r_vkCmdPipelineBarrier(s->cb[i], 0x1000, 0x4000, 0, 1, mb, 0, NULL, 0, NULL);
        r_vkEndCommandBuffer(s->cb[i]);
    }
    HD_LOG("VK: readback on: %u buffers of %llu KB, memory %s", s->n, (unsigned long long)(size >> 10), how);
    return true;
}
static void readback_show(FakeSwap *s, int k)
{
    REAL(VkResult (*)(void *, uint32_t, const uint64_t *, uint32_t, uint64_t), vkWaitForFences);
    REAL(VkResult (*)(void *, uint32_t, const uint64_t *), vkResetFences);
    REAL(VkResult (*)(void *, uint32_t, const void *), vkInvalidateMappedMemoryRanges);
    if (k < 0 || !s->pending[k]) return;
    VkResult r = r_vkWaitForFences(g_device, 1, &s->cfence[k], 1, 2000000000ull);
    r_vkResetFences(g_device, 1, &s->cfence[k]);
    s->pending[k] = false;
    if (r) { static int said; if (said++ < 3) HD_LOG("VK: readback fence -> %d", r); return; }
    if (!s->coherent) {
        uint8_t mr[40] = {}; *(int32_t *)mr = 6; *(uint64_t *)(mr + 16) = s->bmem[k]; *(uint64_t *)(mr + 32) = ~0ull;
        r_vkInvalidateMappedMemoryRanges(g_device, 1, mr);
    }
    hd_fake_show(s->map[k], s->w, s->h, s->format);
}
static VkResult readback_submit(FakeSwap *s, uint32_t i, uint32_t nwait, const uint64_t *wait)
{
    REAL(VkResult (*)(void *, uint32_t, const void *, uint64_t), vkQueueSubmit);
    if (s->pending[i]) readback_show(s, (int)i);   // (not expected: shown one present later)
    std::vector<uint32_t> stages(nwait ? nwait : 1, 0x1000);   // the copy (transfer stage) waits
    uint8_t si[72] = {};
    *(int32_t *)si = 4;
    *(uint32_t *)(si + 16) = nwait; *(const uint64_t **)(si + 24) = wait; *(uint32_t **)(si + 32) = stages.data();
    *(uint32_t *)(si + 40) = 1; *(void *const **)(si + 48) = &s->cb[i];
    VkResult r;
    { std::lock_guard<std::mutex> g(g_qmu); r = r_vkQueueSubmit(g_queue, 1, si, s->cfence[i]); }
    if (r == 0) s->pending[i] = true;
    else { static int said; if (said++ < 3) HD_LOG("VK: readback submit -> %d", r); }
    return r;
}

// ---- swapchain
static ABI_ATTR VkResult f_CreateSwapchainKHR(void *dev, const uint8_t *ci, const void *alloc, uint64_t *out)
{
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkCreateImage);
    REAL(void (*)(void *, uint64_t, void *), vkGetImageMemoryRequirements);
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkAllocateMemory);
    REAL(VkResult (*)(void *, uint64_t, uint64_t, uint64_t), vkBindImageMemory);
    REAL(void (*)(void *, void *), vkGetPhysicalDeviceMemoryProperties);
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkCreateFence);
    FakeSwap *s = new FakeSwap();
    s->n = *(const uint32_t *)(ci + 32); if (s->n < 2) s->n = 2; if (s->n > 3) s->n = 3;
    s->format = *(const int32_t *)(ci + 36);
    s->w = *(const uint32_t *)(ci + 44); s->h = *(const uint32_t *)(ci + 48);
    uint32_t usage = *(const uint32_t *)(ci + 56) | 0x1;   // + transfer src
    uint8_t mp[520] = {};
    r_vkGetPhysicalDeviceMemoryProperties(g_phys, mp);
    uint32_t ntypes = *(uint32_t *)mp;
    for (uint32_t i = 0; i < s->n; i++) {
        uint8_t ic[88] = {};
        *(int32_t *)(ic + 0) = 14;                 // VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO
        *(int32_t *)(ic + 20) = 1;                 // 2D
        *(int32_t *)(ic + 24) = s->format;
        *(uint32_t *)(ic + 28) = s->w; *(uint32_t *)(ic + 32) = s->h; *(uint32_t *)(ic + 36) = 1;
        *(uint32_t *)(ic + 40) = 1; *(uint32_t *)(ic + 44) = 1; *(uint32_t *)(ic + 48) = 1;   // mips, layers, samples
        *(uint32_t *)(ic + 56) = usage;
        VkResult r = r_vkCreateImage(dev, ic, NULL, &s->img[i]);
        if (r) { HD_LOG("VK: fake swapchain image: vkCreateImage -> %d", r); return r; }
        uint64_t req[3]; r_vkGetImageMemoryRequirements(dev, s->img[i], req);
        uint32_t type = 0;
        for (uint32_t t = 0; t < ntypes; t++)
            if ((req[2] >> t & 1) && (*(uint32_t *)(mp + 4 + t * 8) & 1)) { type = t; break; }
        uint8_t ai[32] = {}; *(int32_t *)ai = 5; *(uint64_t *)(ai + 16) = req[0]; *(uint32_t *)(ai + 24) = type;
        r = r_vkAllocateMemory(dev, ai, NULL, &s->mem[i]);
        if (r) { HD_LOG("VK: fake swapchain memory: %d", r); return r; }
        r_vkBindImageMemory(dev, s->img[i], s->mem[i], 0);
    }
    uint8_t fc[24] = {}; *(int32_t *)fc = 8;
    r_vkCreateFence(dev, fc, NULL, &s->fence);
    s->last = -1;
    if (hd_fake_display) readback_init(s, dev, mp, ntypes);
    *out = (uint64_t)(uintptr_t)s;
    HD_LOG("VK: fake swapchain %ux%u, %u images, format %d, usage 0x%x", s->w, s->h, s->n, s->format, usage);
    return 0;
}
static ABI_ATTR void f_DestroySwapchainKHR(void *dev, uint64_t sc, const void *)
{
    REAL(void (*)(void *, uint64_t, const void *), vkDestroyImage);
    REAL(void (*)(void *, uint64_t, const void *), vkFreeMemory);
    REAL(void (*)(void *, uint64_t, const void *), vkDestroyFence);
    REAL(VkResult (*)(void *), vkQueueWaitIdle);
    FakeSwap *s = (FakeSwap *)(uintptr_t)sc;
    if (!s) return;
    if (s->pool) {
        { std::lock_guard<std::mutex> g(g_qmu); r_vkQueueWaitIdle(g_queue); }
        readback_free(s, dev);
    }
    for (uint32_t i = 0; i < s->n; i++) { r_vkDestroyImage(dev, s->img[i], NULL); r_vkFreeMemory(dev, s->mem[i], NULL); }
    r_vkDestroyFence(dev, s->fence, NULL);
    delete s;
}
static ABI_ATTR VkResult f_GetSwapchainImagesKHR(void *, uint64_t sc, uint32_t *n, uint64_t *imgs)
{
    FakeSwap *s = (FakeSwap *)(uintptr_t)sc;
    if (!imgs) { *n = s->n; return 0; }
    uint32_t m = *n < s->n ? *n : s->n;
    for (uint32_t i = 0; i < m; i++) imgs[i] = s->img[i];
    *n = m;
    return m < s->n ? 5 : 0;
}
static VkResult empty_submit(uint32_t nwait, const uint64_t *wait, uint32_t nsig, const uint64_t *sig, uint64_t fence)
{
    REAL(VkResult (*)(void *, uint32_t, const void *, uint64_t), vkQueueSubmit);
    std::vector<uint32_t> stages(nwait ? nwait : 1, 0x10000);   // ALL_COMMANDS
    uint8_t si[72] = {};
    *(int32_t *)si = 4;   // VK_STRUCTURE_TYPE_SUBMIT_INFO
    *(uint32_t *)(si + 16) = nwait; *(const uint64_t **)(si + 24) = wait; *(uint32_t **)(si + 32) = stages.data();
    *(uint32_t *)(si + 56) = nsig; *(const uint64_t **)(si + 64) = sig;
    std::lock_guard<std::mutex> g(g_qmu);
    return r_vkQueueSubmit(g_queue, 1, si, fence);
}
static ABI_ATTR VkResult f_AcquireNextImageKHR(void *, uint64_t sc, uint64_t, uint64_t sem, uint64_t fence, uint32_t *idx)
{
    FakeSwap *s = (FakeSwap *)(uintptr_t)sc;
    *idx = s->next; s->next = (s->next + 1) % s->n;
    if (sem || fence) return empty_submit(0, NULL, sem ? 1 : 0, &sem, fence);
    return 0;
}
static ABI_ATTR VkResult f_QueuePresentKHR(void *q, const uint8_t *pi)
{
    REAL(VkResult (*)(void *, uint32_t, const uint64_t *, uint32_t, uint64_t), vkWaitForFences);
    REAL(VkResult (*)(void *, uint32_t, const uint64_t *), vkResetFences);
    uint32_t nwait = *(const uint32_t *)(pi + 16);
    const uint64_t *wait = *(const uint64_t *const *)(pi + 24);
    uint32_t nsc = *(const uint32_t *)(pi + 32);
    const uint64_t *scs = *(const uint64_t *const *)(pi + 40);
    const uint32_t *idx = *(const uint32_t *const *)(pi + 48);
    VkResult *res = *(VkResult *const *)(pi + 56);
    for (uint32_t i = 0; i < nsc; i++) {
        FakeSwap *s = (FakeSwap *)(uintptr_t)scs[i];
        if (s->pool) {   // shown on screen
            VkResult r = readback_submit(s, idx[i], i == 0 ? nwait : 0, wait);
            int prev = s->last; s->last = (int)idx[i];
            if (prev >= 0 && prev != (int)idx[i]) readback_show(s, prev);
            if (res) res[i] = r;
            continue;
        }
        VkResult r = empty_submit(i == 0 ? nwait : 0, wait, 0, NULL, s->fence);
        if (r == 0) { r_vkWaitForFences(g_device, 1, &s->fence, 1, 2000000000ull); r_vkResetFences(g_device, 1, &s->fence); }
        if (hd_fake_present_hook) hd_fake_present_hook(g_device, q, s->img[idx[i]], s->w, s->h, s->format);
        if (res) res[i] = r;
    }
    hd_frame_done();
    return 0;
}
static ABI_ATTR VkResult f_EnumeratePhysicalDevices(void *inst, uint32_t *n, void **devs)
{
    REAL(VkResult (*)(void *, uint32_t *, void **), vkEnumeratePhysicalDevices);
    VkResult r = r_vkEnumeratePhysicalDevices(inst, n, devs);
    if (devs && *n) g_phys = devs[0];   // the game makes a throwaway instance first: keep the latest
    return r;
}

// ---- accounting (HD_VKSTATS=1): what the game allocates, to see where the memory goes
static std::mutex g_stmu;
static uint64_t st_alloc_bytes, st_alloc_n, st_img_n, st_img_mip1_px, st_img_mipN_px, st_img_mipN_n, st_buf_bytes;
static void st_report(const char *why)
{
    HD_LOG("VKSTATS %s: memory %llu MB in %llu allocations; images %llu (1 mip: %llu Mpx; mipmapped %llu: %llu Mpx); buffers %llu MB",
           why, (unsigned long long)(st_alloc_bytes >> 20), (unsigned long long)st_alloc_n, (unsigned long long)st_img_n,
           (unsigned long long)(st_img_mip1_px >> 20), (unsigned long long)st_img_mipN_n, (unsigned long long)(st_img_mipN_px >> 20),
           (unsigned long long)(st_buf_bytes >> 20));
}
static ABI_ATTR VkResult s_AllocateMemory(void *dev, const uint8_t *ai, const void *alloc, uint64_t *mem)
{
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkAllocateMemory);
    VkResult r = r_vkAllocateMemory(dev, ai, alloc, mem);
    uint64_t sz = *(const uint64_t *)(ai + 16);
    std::lock_guard<std::mutex> g(g_stmu);
    if (r == 0) { st_alloc_bytes += sz; st_alloc_n++; }
    static uint64_t next = 64ull << 20;
    if (st_alloc_bytes >= next) { next += 64ull << 20; st_report("alloc"); }
    if (r) HD_LOG("VKSTATS vkAllocateMemory(%llu MB) -> %d", (unsigned long long)(sz >> 20), r);
    return r;
}
static ABI_ATTR void s_FreeMemory(void *dev, uint64_t mem, const void *alloc)
{
    REAL(void (*)(void *, uint64_t, const void *), vkFreeMemory);
    r_vkFreeMemory(dev, mem, alloc);   // (size not tracked per handle: totals only grow)
}
static ABI_ATTR VkResult s_CreateImage(void *dev, const uint8_t *ci, const void *alloc, uint64_t *img)
{
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkCreateImage);
    uint64_t px = (uint64_t)*(const uint32_t *)(ci + 28) * *(const uint32_t *)(ci + 32) * *(const uint32_t *)(ci + 44);
    uint32_t mips = *(const uint32_t *)(ci + 40);
    {
        std::lock_guard<std::mutex> g(g_stmu);
        st_img_n++;
        if (mips > 1) { st_img_mipN_n++; st_img_mipN_px += px; } else st_img_mip1_px += px;
    }
    return r_vkCreateImage(dev, ci, alloc, img);
}
static ABI_ATTR VkResult s_CreateBuffer(void *dev, const uint8_t *ci, const void *alloc, uint64_t *buf)
{
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkCreateBuffer);
    { std::lock_guard<std::mutex> g(g_stmu); st_buf_bytes += *(const uint64_t *)(ci + 24); }
    return r_vkCreateBuffer(dev, ci, alloc, buf);
}

// ---- hd.cfg texhalf=1: textures at half size (mod TexturasMetade, made by tools/texturas/convert.sh --metade)
// The converted packages keep each texture's original width and height in its header (the engine works out
// the atlas coordinates from them, normalized) but carry ASTC data for half of each side. Here every ASTC
// image is created at half size and its uploads are halved to match; sampling with normalized coordinates
// reads the same picture, at a quarter of the memory.
int hd_texhalf = 0;
static std::mutex g_hmu;
static std::vector<uint64_t> g_half;   // images made at half size (sorted)
static bool is_half(uint64_t img)
{
    std::lock_guard<std::mutex> g(g_hmu);
    return std::binary_search(g_half.begin(), g_half.end(), img);
}
static ABI_ATTR VkResult h_CreateImage(void *dev, const uint8_t *ci, const void *alloc, uint64_t *img)
{
    REAL(VkResult (*)(void *, const void *, const void *, uint64_t *), vkCreateImage);
    int32_t fmt = *(const int32_t *)(ci + 24);
    uint32_t mips = *(const uint32_t *)(ci + 40);
    if (fmt < 157 || fmt > 184 || *(const int32_t *)(ci + 20) != 1 || mips != 1) return r_vkCreateImage(dev, ci, alloc, img);
    uint8_t c[88]; memcpy(c, ci, 88);
    uint32_t w = *(uint32_t *)(c + 28), h = *(uint32_t *)(c + 32);
    *(uint32_t *)(c + 28) = (w + 1) / 2; *(uint32_t *)(c + 32) = (h + 1) / 2;
    VkResult r = r_vkCreateImage(dev, c, alloc, img);
    if (r == 0) {
        std::lock_guard<std::mutex> g(g_hmu);
        g_half.insert(std::upper_bound(g_half.begin(), g_half.end(), *img), *img);
        static int said; if (said++ < 3) HD_LOG("texhalf: ASTC image %ux%u (format %d) made %ux%u", w, h, fmt, (w + 1) / 2, (h + 1) / 2);
    }
    return r;
}
static ABI_ATTR void h_DestroyImage(void *dev, uint64_t img, const void *alloc)
{
    REAL(void (*)(void *, uint64_t, const void *), vkDestroyImage);
    {
        std::lock_guard<std::mutex> g(g_hmu);
        auto it = std::lower_bound(g_half.begin(), g_half.end(), img);
        if (it != g_half.end() && *it == img) g_half.erase(it);
    }
    r_vkDestroyImage(dev, img, alloc);
}
static ABI_ATTR void h_CmdCopyBufferToImage(void *cb, uint64_t buf, uint64_t img, int32_t layout, uint32_t n, const uint8_t *rg)
{
    REAL(void (*)(void *, uint64_t, uint64_t, int32_t, uint32_t, const void *), vkCmdCopyBufferToImage);
    if (!is_half(img)) { r_vkCmdCopyBufferToImage(cb, buf, img, layout, n, rg); return; }
    std::vector<uint8_t> c(rg, rg + n * 56);
    for (uint32_t i = 0; i < n; i++) {
        uint8_t *r = c.data() + i * 56;
        uint32_t *rl = (uint32_t *)(r + 8), *ih = (uint32_t *)(r + 12);
        int32_t *off = (int32_t *)(r + 32); uint32_t *ext = (uint32_t *)(r + 44);
        if (*rl) *rl = (*rl + 1) / 2;
        if (*ih) *ih = (*ih + 1) / 2;
        off[0] /= 2; off[1] /= 2;
        ext[0] = (ext[0] + 1) / 2; ext[1] = (ext[1] + 1) / 2;
    }
    static int said; if (said++ < 3) HD_LOG("texhalf: upload of %u region(s) halved", n);
    r_vkCmdCopyBufferToImage(cb, buf, img, layout, n, c.data());
}

// hd.cfg vkblock=N (MB): device memory requests above N are refused, so the game's allocator (VMA) falls back
// to smaller blocks; with the textures at a quarter its 112 MB blocks stay mostly empty, in memory that is
// never swapped. Requests above N that VMA makes for one resource alone (dedicated) are let through.
int hd_vkblock = 0;
static ABI_ATTR VkResult h_AllocateMemory(void *dev, const uint8_t *ai, const void *alloc, uint64_t *mem)
{
    uint64_t sz = *(const uint64_t *)(ai + 16);
    bool dedicated = false;
    for (const Chain *c = *(const Chain *const *)(ai + 8); c; c = c->pNext) if (c->sType == 1000127001) dedicated = true;
    if (hd_vkblock > 0 && !dedicated && sz > ((uint64_t)hd_vkblock << 20)) {
        static int said; if (said++ < 4) HD_LOG("vkblock: %llu MB refused (limit %d MB)", (unsigned long long)(sz >> 20), hd_vkblock);
        return -2;   // VK_ERROR_OUT_OF_DEVICE_MEMORY: VMA tries 1/2, 1/4, 1/8 of the block
    }
    return s_AllocateMemory(dev, ai, alloc, mem);
}

#define FOVR(n, f) { #n, (uintptr_t)&f }
static DynLibFunction half_overrides[] = {
    FOVR(vkCreateImage, h_CreateImage), FOVR(vkDestroyImage, h_DestroyImage),
    FOVR(vkCmdCopyBufferToImage, h_CmdCopyBufferToImage), FOVR(vkAllocateMemory, h_AllocateMemory),
    { NULL, 0 }
};
static DynLibFunction fake_overrides[] = {
    FOVR(vkGetPhysicalDeviceProperties, f_GetPhysicalDeviceProperties),
    FOVR(vkGetPhysicalDeviceMemoryProperties2, f_GetPhysicalDeviceMemoryProperties2),
    FOVR(vkGetPhysicalDeviceMemoryProperties2KHR, f_GetPhysicalDeviceMemoryProperties2),
    FOVR(vkGetBufferMemoryRequirements2, f_GetBufferMemoryRequirements2),
    FOVR(vkGetBufferMemoryRequirements2KHR, f_GetBufferMemoryRequirements2),
    FOVR(vkGetImageMemoryRequirements2, f_GetImageMemoryRequirements2),
    FOVR(vkGetImageMemoryRequirements2KHR, f_GetImageMemoryRequirements2),
    FOVR(vkBindBufferMemory2, f_BindBufferMemory2),
    FOVR(vkBindBufferMemory2KHR, f_BindBufferMemory2),
    FOVR(vkBindImageMemory2, f_BindImageMemory2),
    FOVR(vkBindImageMemory2KHR, f_BindImageMemory2),
    FOVR(vkQueueSubmit, f_QueueSubmit),
    FOVR(vkQueueWaitIdle, f_QueueWaitIdle),
    FOVR(vkGetDeviceQueue, f_GetDeviceQueue),
    FOVR(vkCmdPipelineBarrier, f_CmdPipelineBarrier),
    FOVR(vkCreateRenderPass, f_CreateRenderPass),
    FOVR(vkCreateShaderModule, f_CreateShaderModule),
    FOVR(vkCreateAndroidSurfaceKHR, f_CreateAndroidSurfaceKHR),
    FOVR(vkDestroySurfaceKHR, f_DestroySurfaceKHR),
    FOVR(vkGetPhysicalDeviceSurfaceSupportKHR, f_GetPhysicalDeviceSurfaceSupportKHR),
    FOVR(vkGetPhysicalDeviceSurfaceCapabilitiesKHR, f_GetPhysicalDeviceSurfaceCapabilitiesKHR),
    FOVR(vkGetPhysicalDeviceSurfaceFormatsKHR, f_GetPhysicalDeviceSurfaceFormatsKHR),
    FOVR(vkGetPhysicalDeviceSurfacePresentModesKHR, f_GetPhysicalDeviceSurfacePresentModesKHR),
    FOVR(vkCreateSwapchainKHR, f_CreateSwapchainKHR),
    FOVR(vkDestroySwapchainKHR, f_DestroySwapchainKHR),
    FOVR(vkGetSwapchainImagesKHR, f_GetSwapchainImagesKHR),
    FOVR(vkAcquireNextImageKHR, f_AcquireNextImageKHR),
    FOVR(vkQueuePresentKHR, f_QueuePresentKHR),
    FOVR(vkEnumeratePhysicalDevices, f_EnumeratePhysicalDevices),
    { NULL, 0 }
};
static DynLibFunction stat_overrides[] = {
    FOVR(vkAllocateMemory, s_AllocateMemory), FOVR(vkFreeMemory, s_FreeMemory),
    FOVR(vkCreateImage, s_CreateImage), FOVR(vkCreateBuffer, s_CreateBuffer),
    { NULL, 0 }
};
static void *fake_override_for(const char *name)
{
    if (hd_texhalf) for (DynLibFunction *f = half_overrides; f->symbol; f++) if (!strcmp(f->symbol, name)) return (void *)f->func;
    if (!hd_fake_wsi) return NULL;
    static bool stats = getenv("HD_VKSTATS") && atoi(getenv("HD_VKSTATS"));
    if (stats) for (DynLibFunction *f = stat_overrides; f->symbol; f++) if (!strcmp(f->symbol, name)) return (void *)f->func;
    for (DynLibFunction *f = fake_overrides; f->symbol; f++) if (!strcmp(f->symbol, name)) return (void *)f->func;
    return NULL;
}
