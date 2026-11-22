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

static ABI_ATTR VkResult b_vkQueuePresentKHR(void *q, const void *info)
{
    hd_frame_done();
    return real_QueuePresent(q, info);
}

#define OVR(n) { #n, (uintptr_t)&b_##n }
static DynLibFunction overrides[] = {
    OVR(vkCreateInstance), OVR(vkEnumerateInstanceExtensionProperties), OVR(vkCreateAndroidSurfaceKHR),
    OVR(vkCreateDevice), OVR(vkQueuePresentKHR), { NULL, 0 }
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

// Called once SDL's window exists, before the guest library is loaded (so_load reads the table).
bool hd_vk_init(void)
{
    void *lib = dlopen("libvulkan.so.1", RTLD_NOW);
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
