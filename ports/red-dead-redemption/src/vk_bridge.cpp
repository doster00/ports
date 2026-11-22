// libhades.so draws with Vulkan: its "mini-Metal" imports ~80 vk* functions from libvulkan.so,
// plus vkCreateAndroidSurfaceKHR. This table is first in so_dynamic_libraries and answers them
// with the host's libvulkan (the Mali blob on dArkOS), except where Android and Linux differ:
//   - vkCreateInstance: VK_KHR_android_surface is dropped from the extension list and the ones SDL
//     needs for its window (VK_KHR_surface, VK_KHR_display...) are added; layers are dropped.
//   - vkEnumerateInstanceExtensionProperties: VK_KHR_android_surface is added to the answer, so
//     the game's own check for it passes.
//   - vkCreateAndroidSurfaceKHR: the surface comes from SDL (VK_KHR_display on the kmsdrm console).
//   - vkCreateDevice: device extensions the Mali does not have are dropped (and logged).
//   - vkQueuePresentKHR: counted for the fps line in the log.
//   - vkGetInstanceProcAddr hands out these same wrappers, as the game may look them up that way.
// Vulkan's own headers are not needed: only the few structs read here are declared below.
#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <string>

#include "platform.h"
#include "so_util.h"
#include "hd.h"

typedef int32_t VkResult;
typedef void (*PFN_vkVoidFunction)(void);
struct VkInstanceCreateInfoLite {
    int32_t sType; const void *pNext; uint32_t flags; const void *pApplicationInfo;
    uint32_t enabledLayerCount; const char *const *ppEnabledLayerNames;
    uint32_t enabledExtensionCount; const char *const *ppEnabledExtensionNames;
};
struct VkDeviceCreateInfoLite {
    int32_t sType; const void *pNext; uint32_t flags; uint32_t queueCreateInfoCount; const void *pQueueCreateInfos;
    uint32_t enabledLayerCount; const char *const *ppEnabledLayerNames;
    uint32_t enabledExtensionCount; const char *const *ppEnabledExtensionNames;
    const void *pEnabledFeatures;
};
struct VkExtensionPropertiesLite { char extensionName[256]; uint32_t specVersion; };

typedef PFN_vkVoidFunction (*PFN_gipa)(void *, const char *);
typedef VkResult (*PFN_createInstance)(const void *, const void *, void **);
typedef VkResult (*PFN_createDevice)(void *, const void *, const void *, void **);
typedef VkResult (*PFN_enumInstExt)(const char *, uint32_t *, VkExtensionPropertiesLite *);
typedef VkResult (*PFN_enumDevExt)(void *, const char *, uint32_t *, VkExtensionPropertiesLite *);
typedef VkResult (*PFN_present)(void *, const void *);

static PFN_gipa real_gipa;
static PFN_createInstance real_CreateInstance;
static PFN_createDevice real_CreateDevice;
static PFN_enumInstExt real_EnumInstExt;
static PFN_enumDevExt real_EnumDevExt;
static PFN_present real_QueuePresent;
static void *g_instance;
static void *g_vklib;   // the host libvulkan.so.1 (hd_vk_init)

#define TRACE(name) do { static int n_; if (n_ < 2) { n_++; HD_LOG("VK call: %s", name); } } while (0)

#include "vk_fake.inc"

static bool has_ext(const std::vector<std::string> &v, const char *e) { for (auto &s : v) if (s == e) return true; return false; }

static ABI_ATTR VkResult b_vkCreateInstance(const void *ci_, const void *alloc, void **inst)
{
    TRACE("vkCreateInstance");
    auto *ci = (const VkInstanceCreateInfoLite *)ci_;
    std::vector<std::string> exts;
    for (uint32_t i = 0; i < ci->enabledExtensionCount; i++) {
        const char *e = ci->ppEnabledExtensionNames[i];
        if (!strcmp(e, "VK_KHR_android_surface")) continue;
        exts.push_back(e);
    }
    if (!hd_fake_wsi) {
        unsigned n = 0; SDL_Vulkan_GetInstanceExtensions(hd_window(), &n, NULL);
        std::vector<const char *> sdl(n);
        if (n) SDL_Vulkan_GetInstanceExtensions(hd_window(), &n, sdl.data());
        for (const char *e : sdl) if (!has_ext(exts, e)) exts.push_back(e);
    }
    // keep only what this instance supports (the debug extras the game may add)
    std::vector<VkExtensionPropertiesLite> sup; uint32_t cnt = 0;
    real_EnumInstExt(NULL, &cnt, NULL); sup.resize(cnt); real_EnumInstExt(NULL, &cnt, sup.data());
    std::vector<const char *> use;
    for (auto &e : exts) {
        bool ok = false; for (auto &s : sup) if (e == s.extensionName) { ok = true; break; }
        if (ok) use.push_back(e.c_str()); else HD_LOG("VK: instance extension %s dropped (not supported)", e.c_str());
    }
    VkInstanceCreateInfoLite c = *ci;
    c.enabledLayerCount = 0; c.ppEnabledLayerNames = NULL;
    c.enabledExtensionCount = (uint32_t)use.size(); c.ppEnabledExtensionNames = use.data();
    uint8_t app[48];
    if (hd_fake_wsi && ci->pApplicationInfo) {   // a 1.0 driver may refuse apiVersion 1.1: ask for 1.0
        memcpy(app, ci->pApplicationInfo, 48);
        *(uint32_t *)(app + 44) = 1u << 22;
        c.pApplicationInfo = app;
    }
    VkResult r = real_CreateInstance(&c, alloc, inst);
    HD_LOG("VK: vkCreateInstance -> %d (%u extensions)", r, (unsigned)use.size());
    if (r == 0) g_instance = *inst;
    return r;
}

static ABI_ATTR VkResult b_vkEnumerateInstanceExtensionProperties(const char *layer, uint32_t *count, VkExtensionPropertiesLite *props)
{
    TRACE("vkEnumerateInstanceExtensionProperties");
    uint32_t n = 0;
    VkResult r = real_EnumInstExt(layer, &n, NULL);
    if (r != 0) return r;
    std::vector<VkExtensionPropertiesLite> all(n);
    if (n) real_EnumInstExt(layer, &n, all.data());
    bool have = false; for (auto &e : all) if (!strcmp(e.extensionName, "VK_KHR_android_surface")) have = true;
    if (!layer && !have) { VkExtensionPropertiesLite a = {}; strcpy(a.extensionName, "VK_KHR_android_surface"); a.specVersion = 6; all.push_back(a); }
    if (!layer && hd_fake_wsi) {
        bool s = false; for (auto &e : all) if (!strcmp(e.extensionName, "VK_KHR_surface")) s = true;
        if (!s) { VkExtensionPropertiesLite a = {}; strcpy(a.extensionName, "VK_KHR_surface"); a.specVersion = 25; all.push_back(a); }
    }
    if (!props) { *count = (uint32_t)all.size(); return 0; }
    uint32_t m = *count < all.size() ? *count : (uint32_t)all.size();
    for (uint32_t i = 0; i < m; i++) props[i] = all[i];
    *count = m;
    return m < all.size() ? 5 /* VK_INCOMPLETE */ : 0;
}

static ABI_ATTR VkResult b_vkCreateAndroidSurfaceKHR(void *instance, const void *, const void *, uint64_t *surface)
{
    TRACE("vkCreateAndroidSurfaceKHR");
    VkSurfaceKHR s = 0;
    if (!SDL_Vulkan_CreateSurface(hd_window(), (VkInstance)instance, &s)) {
        HD_LOG("VK: SDL_Vulkan_CreateSurface failed: %s", SDL_GetError());
        return -3; /* VK_ERROR_INITIALIZATION_FAILED */
    }
    *surface = (uint64_t)s;
    int w, h; hd_drawable_size(&w, &h);
    HD_LOG("VK: surface %p from SDL, window %dx%d", (void *)s, w, h);
    return 0;
}

static ABI_ATTR VkResult b_vkCreateDevice(void *phys, const void *ci_, const void *alloc, void **dev)
{
    TRACE("vkCreateDevice");
    auto *ci = (const VkDeviceCreateInfoLite *)ci_;
    uint32_t cnt = 0; real_EnumDevExt(phys, NULL, &cnt, NULL);
    std::vector<VkExtensionPropertiesLite> sup(cnt); real_EnumDevExt(phys, NULL, &cnt, sup.data());
    std::vector<const char *> use;
    for (uint32_t i = 0; i < ci->enabledExtensionCount; i++) {
        const char *e = ci->ppEnabledExtensionNames[i];
        bool ok = false; for (auto &s : sup) if (!strcmp(e, s.extensionName)) { ok = true; break; }
        if (ok) use.push_back(e); else HD_LOG("VK: device extension %s dropped (not supported)", e);
    }
    VkDeviceCreateInfoLite c = *ci;
    c.enabledLayerCount = 0; c.ppEnabledLayerNames = NULL;
    c.enabledExtensionCount = (uint32_t)use.size(); c.ppEnabledExtensionNames = use.data();
    VkResult r = real_CreateDevice(phys, &c, alloc, dev);
    HD_LOG("VK: vkCreateDevice -> %d (%u extensions)", r, (unsigned)use.size());
    return r;
}

// Device extensions librdr.so asks for that the Mali G52 blob (g29p1, Vulkan 1.3) does not list by name
// (checked 16/11/2026): listed here, dropped again in b_vkCreateDevice.
//   VK_EXT_descriptor_indexing  promoted to core in 1.2: the features are there
//   VK_EXT_depth_clip_enable    its pNext struct is ignored by the driver
//   VK_EXT_hdr_metadata         vkSetHdrMetadataEXT does nothing here (no HDR panel)
// VK_GOOGLE_display_timing stays out: Swappy would call functions that do not exist.
static const char *g_spoof_dev_ext[][2] = {
    { "VK_EXT_descriptor_indexing", "2" }, { "VK_EXT_depth_clip_enable", "1" }, { "VK_EXT_hdr_metadata", "2" },
};
static ABI_ATTR VkResult b_vkEnumerateDeviceExtensionProperties(void *phys, const char *layer, uint32_t *count, VkExtensionPropertiesLite *props)
{
    TRACE("vkEnumerateDeviceExtensionProperties");
    uint32_t n = 0;
    VkResult r = real_EnumDevExt(phys, layer, &n, NULL);
    if (r != 0) return r;
    std::vector<VkExtensionPropertiesLite> all(n);
    if (n) real_EnumDevExt(phys, layer, &n, all.data());
    if (!layer)
        for (auto &sp : g_spoof_dev_ext) {
            bool have = false; for (auto &e : all) if (!strcmp(e.extensionName, sp[0])) have = true;
            if (!have) { VkExtensionPropertiesLite a = {}; strcpy(a.extensionName, sp[0]); a.specVersion = (uint32_t)atoi(sp[1]); all.push_back(a); }
        }
    static int said; if (!props && said++ < 2) HD_LOG("VK: %zu device extensions listed (%zu added)", all.size(), all.size() - n);
    if (!props) { *count = (uint32_t)all.size(); return 0; }
    uint32_t m = *count < all.size() ? *count : (uint32_t)all.size();
    for (uint32_t i = 0; i < m; i++) props[i] = all[i];
    *count = m;
    return m < all.size() ? 5 /* VK_INCOMPLETE */ : 0;
}
static ABI_ATTR void b_vkSetHdrMetadataEXT(void *, uint32_t, const void *, const void *) {}

// ---- rdloader: what the game asks of the swapchain, and every presentation call that is slow or fails
// (16/11/2026: the render thread sat in VkDisplay_c::SwapBuffers, one black frame every 2 s)
static void *vk_real(const char *n) { return g_vklib ? dlsym(g_vklib, n) : NULL; }
static uint32_t rd32(const void *p, size_t off) { uint32_t v; memcpy(&v, (const char *)p + off, 4); return v; }
static int g_vklog = 400;   // lines left
static ABI_ATTR VkResult b_vkCreateSwapchainKHR(void *dev, const void *ci, const void *alloc, uint64_t *sc)
{
    static auto real = (VkResult (*)(void *, const void *, const void *, uint64_t *))vk_real("vkCreateSwapchainKHR");
    HD_LOG("VK: vkCreateSwapchainKHR images>=%u format %u colorspace %u extent %ux%u usage 0x%x preTransform 0x%x alpha 0x%x presentMode %u",
           rd32(ci, 32), rd32(ci, 36), rd32(ci, 40), rd32(ci, 44), rd32(ci, 48), rd32(ci, 56), rd32(ci, 80), rd32(ci, 84), rd32(ci, 88));
    VkResult r = real(dev, ci, alloc, sc);
    HD_LOG("VK: vkCreateSwapchainKHR -> %d (%p)", r, sc ? (void *)*sc : NULL);
    return r;
}
static ABI_ATTR VkResult b_vkGetPhysicalDeviceSurfaceCapabilitiesKHR(void *phys, uint64_t surface, void *caps)
{
    static auto real = (VkResult (*)(void *, uint64_t, void *))vk_real("vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    VkResult r = real(phys, surface, caps);
    static int said;
    if (said++ < 3) HD_LOG("VK: surface caps -> %d: images %u..%u, current %ux%u, min %ux%u, max %ux%u, transforms 0x%x (current 0x%x), alpha 0x%x, usage 0x%x",
                           r, rd32(caps, 0), rd32(caps, 4), rd32(caps, 8), rd32(caps, 12), rd32(caps, 16), rd32(caps, 20), rd32(caps, 24), rd32(caps, 28),
                           rd32(caps, 36), rd32(caps, 40), rd32(caps, 44), rd32(caps, 48));
    return r;
}
static ABI_ATTR VkResult b_vkAcquireNextImageKHR(void *dev, uint64_t sc, uint64_t timeout, uint64_t sem, uint64_t fence, uint32_t *idx)
{
    static auto real = (VkResult (*)(void *, uint64_t, uint64_t, uint64_t, uint64_t, uint32_t *))vk_real("vkAcquireNextImageKHR");
    Uint32 t0 = SDL_GetTicks();
    VkResult r = real(dev, sc, timeout, sem, fence, idx);
    Uint32 dt = SDL_GetTicks() - t0;
    if ((r != 0 || dt > 200) && g_vklog > 0) { g_vklog--; HD_LOG("VK: vkAcquireNextImageKHR -> %d after %u ms (timeout %llu ns, image %u)", r, dt, (unsigned long long)timeout, idx ? *idx : 0); }
    return r;
}
static ABI_ATTR VkResult b_vkWaitForFences(void *dev, uint32_t n, const uint64_t *fences, uint32_t all, uint64_t timeout)
{
    static auto real = (VkResult (*)(void *, uint32_t, const uint64_t *, uint32_t, uint64_t))vk_real("vkWaitForFences");
    Uint32 t0 = SDL_GetTicks();
    VkResult r = real(dev, n, fences, all, timeout);
    Uint32 dt = SDL_GetTicks() - t0;
    if ((r != 0 || dt > 200) && g_vklog > 0) { g_vklog--; HD_LOG("VK: vkWaitForFences(%u) -> %d after %u ms (timeout %llu ns)", n, r, dt, (unsigned long long)timeout); }
    return r;
}
static ABI_ATTR VkResult b_vkQueueSubmit(void *q, uint32_t n, const void *submits, uint64_t fence)
{
    static auto real = (VkResult (*)(void *, uint32_t, const void *, uint64_t))vk_real("vkQueueSubmit");
    Uint32 t0 = SDL_GetTicks();
    VkResult r = real(q, n, submits, fence);
    Uint32 dt = SDL_GetTicks() - t0;
    if ((r != 0 || dt > 200) && g_vklog > 0) { g_vklog--; HD_LOG("VK: vkQueueSubmit(%u) -> %d after %u ms", n, r, dt); }
    return r;
}
static ABI_ATTR VkResult b_vkQueueWaitIdle(void *q)
{
    static auto real = (VkResult (*)(void *))vk_real("vkQueueWaitIdle");
    Uint32 t0 = SDL_GetTicks();
    VkResult r = real(q);
    Uint32 dt = SDL_GetTicks() - t0;
    if ((r != 0 || dt > 200) && g_vklog > 0) { g_vklog--; HD_LOG("VK: vkQueueWaitIdle -> %d after %u ms", r, dt); }
    return r;
}
static ABI_ATTR VkResult b_vkDeviceWaitIdle(void *d)
{
    static auto real = (VkResult (*)(void *))vk_real("vkDeviceWaitIdle");
    Uint32 t0 = SDL_GetTicks();
    VkResult r = real(d);
    Uint32 dt = SDL_GetTicks() - t0;
    if ((r != 0 || dt > 200) && g_vklog > 0) { g_vklog--; HD_LOG("VK: vkDeviceWaitIdle -> %d after %u ms", r, dt); }
    return r;
}

static unsigned long long rd_draws, rd_indexed, rd_passes;
static ABI_ATTR VkResult b_vkQueuePresentKHR(void *q, const void *info)
{
    static unsigned frames;
    if (++frames % 120 == 0) HD_LOG("RD_DIAG frames %u draws %llu indexed %llu passes %llu", frames, __atomic_load_n(&rd_draws,__ATOMIC_RELAXED), __atomic_load_n(&rd_indexed,__ATOMIC_RELAXED), __atomic_load_n(&rd_passes,__ATOMIC_RELAXED));
    hd_frame_done();
    Uint32 t0 = SDL_GetTicks();
    VkResult r = real_QueuePresent(q, info);
    Uint32 dt = SDL_GetTicks() - t0;
    if ((r != 0 || dt > 200) && g_vklog > 0) { g_vklog--; HD_LOG("VK: vkQueuePresentKHR -> %d after %u ms", r, dt); }
    return r;
}


// RD_DIAG: observe actual driver results without changing rendering behavior.

static ABI_ATTR void b_vkCmdDraw(void *cb, uint32_t v, uint32_t n, uint32_t first, uint32_t inst) {
    static auto real = (void (*)(void *, uint32_t, uint32_t, uint32_t, uint32_t))vk_real("vkCmdDraw");
    __atomic_fetch_add(&rd_draws, 1, __ATOMIC_RELAXED); real(cb,v,n,first,inst);
}
static ABI_ATTR void b_vkCmdDrawIndexed(void *cb, uint32_t v, uint32_t n, uint32_t first, int32_t off, uint32_t inst) {
    static auto real = (void (*)(void *, uint32_t, uint32_t, uint32_t, int32_t, uint32_t))vk_real("vkCmdDrawIndexed");
    __atomic_fetch_add(&rd_indexed, 1, __ATOMIC_RELAXED); real(cb,v,n,first,off,inst);
}
static ABI_ATTR void b_vkCmdBeginRenderPass(void *cb, const void *info, uint32_t contents) {
    static auto real = (void (*)(void *, const void *, uint32_t))vk_real("vkCmdBeginRenderPass");
    __atomic_fetch_add(&rd_passes, 1, __ATOMIC_RELAXED); real(cb,info,contents);
}
static ABI_ATTR VkResult b_vkCreateGraphicsPipelines(void *d, uint64_t cache, uint32_t n, const void *ci, const void *a, uint64_t *out) {
    static auto real = (VkResult (*)(void *, uint64_t, uint32_t, const void *, const void *, uint64_t *))vk_real("vkCreateGraphicsPipelines");
    
    if(getenv("RD_PIPELINE_DETAILS")) {
        static unsigned details;
        if(details++<6 && n) {
            const uint8_t *stages; memcpy(&stages,(const char *)ci+24,8);
            uint32_t ns=rd32(ci,20);
            for(uint32_t j=0;j<ns;j++) {
                uint64_t module; const char *entry;
                memcpy(&module,stages+j*48+24,8); memcpy(&entry,stages+j*48+32,8);
                HD_LOG("RD_PIPE stage %u module %llx entry %s",rd32(stages+j*48,20),(unsigned long long)module,entry);
            }
        }
    }
    VkResult r=real(d,cache,n,ci,a,out);
    static unsigned calls; unsigned c=__atomic_add_fetch(&calls,1,__ATOMIC_RELAXED);
    if(r || c<=5) HD_LOG("RD_DIAG graphics pipeline call %u count %u result %d",c,n,r);
    return r;
}
static ABI_ATTR VkResult b_vkCreateShaderModule(void *d, const void *ci, const void *a, uint64_t *out) {
    static auto real = (VkResult (*)(void *, const void *, const void *, uint64_t *))vk_real("vkCreateShaderModule");
    // Opt-in local diagnostic dump of user-provided shaders.
    if (const char *dir=getenv("RD_SHADER_DUMP")) {
        static unsigned sequence; unsigned id=__atomic_add_fetch(&sequence,1,__ATOMIC_RELAXED);
        if(id<=32) {
            size_t bytes; const void *code;
            memcpy(&bytes,(const char *)ci+24,sizeof(bytes));
            memcpy(&code,(const char *)ci+32,sizeof(code));
            char path[512]; snprintf(path,sizeof(path),"%s/shader-%u.spv",dir,id);
            if(FILE *f=fopen(path,"wb")) { fwrite(code,1,bytes,f); fclose(f); }
        }
    }

    std::vector<uint32_t> trimmed;
    uint8_t adjusted[40];
    if (getenv("RD_TRIM_UNUSED")) {
        size_t bytes; const uint32_t *words;
        memcpy(&bytes,(const char *)ci+24,sizeof(bytes));
        memcpy(&words,(const char *)ci+32,sizeof(words));
        bool safe=bytes>=20 && bytes%4==0 && words[0]==0x07230203;
        size_t count=bytes/4;
        for(size_t i=5; safe && i<count;) {
            uint32_t n=words[i]>>16, op=words[i]&65535;
            if(!n || i+n>count) { safe=false; break; }
            if(op==29 || (op==17 && n==2 && words[i+1]>=5301 && words[i+1]<=5312 && words[i+1]!=5302)) safe=false;
            i+=n;
        }
        if(safe) {
            trimmed.assign(words,words+5);
            for(size_t i=5;i<count;) {
                uint32_t n=words[i]>>16, op=words[i]&65535;
                bool drop=op==17 && n==2 && words[i+1]==5302;
                if(op==10 && n>1) {
                    const char *ext=(const char *)(words+i+1);
                    const char expected[]="SPV_EXT_descriptor_indexing";
                    if((n-1)*4>=sizeof(expected) && !memcmp(ext,expected,sizeof(expected))) drop=true;
                }
                if(!drop) trimmed.insert(trimmed.end(),words+i,words+i+n);
                i+=n;
            }
            if(trimmed.size()!=count) {
                memcpy(adjusted,ci,40); bytes=trimmed.size()*4; const void *data=trimmed.data();
                memcpy(adjusted+24,&bytes,sizeof(bytes)); memcpy(adjusted+32,&data,sizeof(data)); ci=adjusted;
                static unsigned reports; if(reports++<8) HD_LOG("RD_DIAG removed unused descriptor indexing declaration");
            }
        }
    }
    VkResult r=real(d,ci,a,out); if(r) HD_LOG("RD_DIAG shader result %d",r); return r;
}


static ABI_ATTR VkResult b_vkCreateDescriptorSetLayout(void *d,const void *ci,const void *a,uint64_t *out) {
    static auto real=(VkResult (*)(void *,const void *,const void *,uint64_t *))vk_real("vkCreateDescriptorSetLayout");
    uint32_t n=rd32(ci,20); const uint8_t *bindings; memcpy(&bindings,(const char *)ci+24,8);
    static unsigned calls; if(calls++<20) {
        HD_LOG("RD_LAYOUT flags %u bindings %u",rd32(ci,16),n);
        for(uint32_t i=0;i<n && i<20;i++) HD_LOG("RD_LAYOUT binding %u type %u count %u stages %x",rd32(bindings+i*24,0),rd32(bindings+i*24,4),rd32(bindings+i*24,8),rd32(bindings+i*24,12));
    }
    return real(d,ci,a,out);
}


static ABI_ATTR void b_vkUpdateDescriptorSets(void *d,uint32_t n,const void *writes,uint32_t nc,const void *copies) {
    static auto real=(void (*)(void *,uint32_t,const void *,uint32_t,const void *))vk_real("vkUpdateDescriptorSets");
    if(getenv("RD_DESCRIPTOR_USAGE")) {
        static uint32_t high[16]={};
        for(uint32_t i=0;i<n;i++) {
            const char *w=(const char *)writes+i*64;
            uint32_t type=rd32(w,36), end=rd32(w,28)+rd32(w,32);
            if(type<16 && end>high[type]) { high[type]=end; if(end<=130 || end%256==0) HD_LOG("RD_USAGE type %u binding %u end %u",type,rd32(w,24),end); }
        }
    }
    real(d,n,writes,nc,copies);
}

#define OVR(n) { #n, (uintptr_t)&b_##n }
static DynLibFunction overrides[] = {
    OVR(vkUpdateDescriptorSets),
    OVR(vkCreateDescriptorSetLayout),
    OVR(vkCmdDraw), OVR(vkCmdDrawIndexed), OVR(vkCmdBeginRenderPass), OVR(vkCreateGraphicsPipelines), OVR(vkCreateShaderModule),
    OVR(vkCreateInstance), OVR(vkEnumerateInstanceExtensionProperties), OVR(vkCreateAndroidSurfaceKHR),
    OVR(vkCreateDevice), OVR(vkQueuePresentKHR), OVR(vkEnumerateDeviceExtensionProperties), OVR(vkSetHdrMetadataEXT),
    OVR(vkCreateSwapchainKHR), OVR(vkAcquireNextImageKHR), OVR(vkWaitForFences), OVR(vkQueueSubmit),
    OVR(vkQueueWaitIdle), OVR(vkDeviceWaitIdle),
    OVR(vkGetPhysicalDeviceSurfaceCapabilitiesKHR),
    { NULL, 0 }
};
static void *override_for(const char *name)
{
    if (void *o = fake_override_for(name)) return o;
    for (DynLibFunction *f = overrides; f->symbol; f++) if (!strcmp(f->symbol, name)) return (void *)f->func;
    return NULL;
}

static ABI_ATTR PFN_vkVoidFunction b_vkGetInstanceProcAddr(void *instance, const char *name)
{
    if (void *o = override_for(name)) return (PFN_vkVoidFunction)o;
    return real_gipa(instance, name);
}
static ABI_ATTR PFN_vkVoidFunction b_vkGetDeviceProcAddr(void *device, const char *name)
{
    if (void *o = override_for(name)) return (PFN_vkVoidFunction)o;
    typedef PFN_vkVoidFunction (*PFN_gdpa)(void *, const char *);
    PFN_gdpa real = (PFN_gdpa)real_gipa(g_instance, "vkGetDeviceProcAddr");
    return real ? real(device, name) : NULL;
}

// Before the game: can this window get a Vulkan surface at all? Some dArkOS builds give VK_KHR_display only
// the panel's own (portrait) mode, and SDL then refuses every surface for the landscape window ("couldn't
// find a predefined mode for that window size"): the game would wait for one forever. main.cpp falls back
// to wsi=fake when this says no.
bool hd_vk_surface_ok(SDL_Window *win)
{
    if (SDL_Vulkan_LoadLibrary(NULL) != 0) { HD_LOG("VK test: SDL_Vulkan_LoadLibrary: %s", SDL_GetError()); return false; }
    bool ok = false;
    PFN_gipa gipa = (PFN_gipa)SDL_Vulkan_GetVkGetInstanceProcAddr();
    auto create = gipa ? (PFN_createInstance)gipa(NULL, "vkCreateInstance") : NULL;
    unsigned n = 0;
    if (create && SDL_Vulkan_GetInstanceExtensions(win, &n, NULL)) {
        std::vector<const char *> ext(n);
        SDL_Vulkan_GetInstanceExtensions(win, &n, ext.data());
        VkInstanceCreateInfoLite ci = {};
        ci.sType = 1;   // VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO
        ci.enabledExtensionCount = n; ci.ppEnabledExtensionNames = ext.data();
        void *inst = NULL;
        if (create(&ci, NULL, &inst) == 0 && inst) {
            VkSurfaceKHR s = 0;
            ok = SDL_Vulkan_CreateSurface(win, (VkInstance)inst, &s);
            if (!ok) HD_LOG("VK test: no surface for the window: %s", SDL_GetError());
            typedef void (*PFN_destroySurface)(void *, uint64_t, const void *);
            typedef void (*PFN_destroyInstance)(void *, const void *);
            auto ds = (PFN_destroySurface)gipa(inst, "vkDestroySurfaceKHR");
            auto di = (PFN_destroyInstance)gipa(inst, "vkDestroyInstance");
            if (ok && ds) ds(inst, (uint64_t)s, NULL);
            if (di) di(inst, NULL);
        } else HD_LOG("VK test: vkCreateInstance failed");
    }
    SDL_Vulkan_UnloadLibrary();
    return ok;
}

static DynLibFunction g_table[160];
DynLibFunction *hd_vk_table(void) { return g_table; }

// dlsym(libvulkan, "vk...") from the guest (librdr.so looks up ~190 by name, more than vk_names.inc):
// our wrapper when there is one, else the host libvulkan's own export
void *hd_vk_export(const char *name)
{
    if (!strcmp(name, "vkGetInstanceProcAddr")) return (void *)&b_vkGetInstanceProcAddr;
    if (!strcmp(name, "vkGetDeviceProcAddr")) return (void *)&b_vkGetDeviceProcAddr;
    if (hd_texhalf) for (DynLibFunction *f = half_overrides; f->symbol; f++) if (!strcmp(f->symbol, name)) return (void *)f->func;
    if (void *o = override_for(name)) return o;
    void *p = g_vklib ? dlsym(g_vklib, name) : NULL;
    if (!p && g_instance) p = (void *)real_gipa(g_instance, name);
    // an extension name promoted to core (vkGetPhysicalDeviceFeatures2KHR -> ...2): the loader exports
    // only the core name
    size_t l = strlen(name);
    if (!p && l > 3 && !strcmp(name + l - 3, "KHR")) {
        std::string core(name, l - 3);
        if (void *o = override_for(core.c_str())) return o;
        p = g_vklib ? dlsym(g_vklib, core.c_str()) : NULL;
        if (p) { static int said; if (said++ < 16) HD_LOG("VK: %s -> %s", name, core.c_str()); }
    }
    return p;
}

// Called once SDL's window exists, before the guest library is loaded (so_load reads the table).
bool hd_vk_init(void)
{
    void *lib = dlopen("libvulkan.so.1", RTLD_NOW);
    g_vklib = lib;
    if (hd_fake_wsi) {   // no Vulkan window from SDL here: the loader straight
        real_gipa = lib ? (PFN_gipa)dlsym(lib, "vkGetInstanceProcAddr") : NULL;
    } else {
        if (SDL_Vulkan_LoadLibrary(NULL) != 0) { HD_LOG("SDL_Vulkan_LoadLibrary: %s", SDL_GetError()); return false; }
        real_gipa = (PFN_gipa)SDL_Vulkan_GetVkGetInstanceProcAddr();
    }
    if (!real_gipa) { HD_LOG("no vkGetInstanceProcAddr"); return false; }
    real_CreateInstance = (PFN_createInstance)real_gipa(NULL, "vkCreateInstance");
    real_EnumInstExt = (PFN_enumInstExt)real_gipa(NULL, "vkEnumerateInstanceExtensionProperties");
    // the loader exports every core and WSI entry point by name
    auto exported = [&](const char *n) -> void * { return lib ? dlsym(lib, n) : NULL; };
    real_CreateDevice = (PFN_createDevice)exported("vkCreateDevice");
    real_EnumDevExt = (PFN_enumDevExt)exported("vkEnumerateDeviceExtensionProperties");
    real_QueuePresent = (PFN_present)exported("vkQueuePresentKHR");
    if (!real_CreateInstance || !real_EnumInstExt || !real_CreateDevice || !real_EnumDevExt || (!real_QueuePresent && !hd_fake_wsi)) {
        HD_LOG("libvulkan.so.1 lacks a basic entry point"); return false;
    }
    int n = 0;
    auto add = [&](const char *name, void *fn) { if (n < 158) { g_table[n].symbol = name; g_table[n].func = (uintptr_t)fn; n++; } };
    add("vkGetInstanceProcAddr", (void *)&b_vkGetInstanceProcAddr);
    add("vkGetDeviceProcAddr", (void *)&b_vkGetDeviceProcAddr);
    if (hd_texhalf) for (DynLibFunction *f = half_overrides; f->symbol; f++) add(f->symbol, (void *)f->func);
    if (hd_fake_wsi) for (DynLibFunction *f = fake_overrides; f->symbol; f++) add(f->symbol, (void *)f->func);
    if (hd_fake_wsi && getenv("HD_VKSTATS") && atoi(getenv("HD_VKSTATS")))
        for (DynLibFunction *f = stat_overrides; f->symbol; f++) add(f->symbol, (void *)f->func);
    for (DynLibFunction *f = overrides; f->symbol; f++) if (!fake_override_for(f->symbol)) add(f->symbol, (void *)f->func);
#define X(name) if (!override_for(#name) && strcmp(#name, "vkGetInstanceProcAddr") && strcmp(#name, "vkGetDeviceProcAddr")) { \
        void *p = exported(#name); if (p) add(#name, p); else HD_LOG("VK: host libvulkan has no " #name); }
#include "vk_names.inc"
#undef X
    g_table[n].symbol = NULL; g_table[n].func = 0;
    HD_LOG("VK: %d entries bridged", n);
    return true;
}
