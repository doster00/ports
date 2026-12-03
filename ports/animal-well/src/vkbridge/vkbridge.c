// vkbridge: libvulkan.so.1 fina para o NSMBW (aurora/Dawn) no dArkOS (KMSDRM, sem X11/Wayland).
//
// O Dawn no Linux só cria superfície Vulkan de Xlib/XCB/Wayland. No console a imagem sai por
// VK_KHR_display (plano de display do libmali). Esta biblioteca fica na frente da libvulkan real:
//   - vkEnumerateInstanceExtensionProperties: acrescenta VK_KHR_xlib_surface à lista;
//   - vkCreateInstance: troca VK_KHR_xlib_surface por VK_KHR_display;
//   - vkCreateXlibSurfaceKHR: cria uma superfície de plano de display (vkCreateDisplayPlaneSurfaceKHR);
//   - vkGetPhysicalDeviceXlibPresentationSupportKHR: sim.
// O resto passa direto para a libvulkan real.
//
// Ambiente:
//   VKBRIDGE_REAL    caminho da libvulkan real (padrão: tenta os caminhos usuais)
//   VKBRIDGE_MODE    LARGURAxALTURA do modo desejado (padrão: o primeiro / preferido)
//   VKBRIDGE_ROTATE  0, 90, 180 ou 270 (transformação da superfície, se o plano aceitar)
//   VKBRIDGE_LOG     1 = registra no stderr
// (sem VK_USE_PLATFORM_XLIB_KHR: o vulkan.h só testa se está definido; os tipos Xlib vão abaixo)
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <vulkan/vulkan.h>

typedef struct _XDisplay Display;
typedef unsigned long Window;
typedef unsigned long VisualID;
typedef VkFlags VkXlibSurfaceCreateFlagsKHR;
typedef struct VkXlibSurfaceCreateInfoKHR {
    VkStructureType sType;
    const void* pNext;
    VkXlibSurfaceCreateFlagsKHR flags;
    Display* dpy;
    Window window;
} VkXlibSurfaceCreateInfoKHR;

#define EXPORT __attribute__((visibility("default")))
#define XLIB_EXT "VK_KHR_xlib_surface"

static void* g_real;
static PFN_vkGetInstanceProcAddr g_gipa;
static VkInstance g_inst;
static VkInstance g_disp_owner;                 /* VKBRIDGE_DISPLAY=first: instância que tem VK_KHR_display */
static pthread_mutex_t g_disp_mtx = PTHREAD_MUTEX_INITIALIZER;
static int g_log = -1;

#define LOG(...)                                                                                   \
    do {                                                                                           \
        if (g_log < 0) g_log = getenv("VKBRIDGE_LOG") && atoi(getenv("VKBRIDGE_LOG"));             \
        if (g_log) { fprintf(stderr, "[vkbridge] " __VA_ARGS__); fputc('\n', stderr); }            \
    } while (0)

static int load_real(void) {
    if (g_gipa) return 1;
    const char* env = getenv("VKBRIDGE_REAL");
    const char* paths[] = {env, "/usr/lib/aarch64-linux-gnu/libvulkan.so.1", "/usr/lib/libvulkan.so.1",
                           "/usr/lib/aarch64-linux-gnu/libmali.so", "/usr/lib/libmali.so", NULL};
    for (int i = 0; i < (int)(sizeof(paths) / sizeof(paths[0])); i++) {
        if (!paths[i]) continue;
        g_real = dlopen(paths[i], RTLD_NOW | RTLD_LOCAL);
        if (!g_real) continue;
        g_gipa = (PFN_vkGetInstanceProcAddr)dlsym(g_real, "vkGetInstanceProcAddr");
        if (g_gipa) {
            LOG("libvulkan real: %s", paths[i]);
            return 1;
        }
        dlclose(g_real);
        g_real = NULL;
    }
    fprintf(stderr, "[vkbridge] libvulkan real não encontrada (defina VKBRIDGE_REAL)\n");
    return 0;
}

#define REAL(inst, fn) ((PFN_##fn)g_gipa((inst), #fn))

static VkResult VKAPI_CALL b_EnumerateInstanceExtensionProperties(const char* layer, uint32_t* count,
                                                                  VkExtensionProperties* props) {
    if (!load_real()) return VK_ERROR_INITIALIZATION_FAILED;
    PFN_vkEnumerateInstanceExtensionProperties fn = REAL(NULL, vkEnumerateInstanceExtensionProperties);
    if (layer) return fn(layer, count, props);
    uint32_t n = 0;
    VkResult r = fn(NULL, &n, NULL);
    if (r != VK_SUCCESS) return r;
    VkExtensionProperties* all = calloc(n + 1, sizeof(*all));
    r = fn(NULL, &n, all);
    int has = 0;
    for (uint32_t i = 0; i < n; i++)
        if (!strcmp(all[i].extensionName, XLIB_EXT)) has = 1;
    if (!has) {
        strcpy(all[n].extensionName, XLIB_EXT);
        all[n].specVersion = 6;
        n++;
    }
    if (!props) {
        *count = n;
    } else {
        uint32_t c = *count < n ? *count : n;
        memcpy(props, all, c * sizeof(*all));
        r = c < n ? VK_INCOMPLETE : VK_SUCCESS;
        *count = c;
    }
    free(all);
    return r;
}

// VKBRIDGE_DISPLAY=shared: na libmali do RK3562 só vê a tela a instância criada quando NENHUMA outra está viva no
// processo, tenha ela VK_KHR_display ou não (experiments/2026-12-01-vkdisplay/vkdisp3.c). No Wine a instância do
// wined3d vive o tempo todo, então a do vkd3d nunca vê a tela. Aqui existe uma instância real só, criada na 1ª
// chamada com todas as extensões do driver e a versão máxima; as outras chamadas recebem o mesmo handle (contagem de
// referências; destruída de verdade quando a última sai).
static VkInstance g_shared;
static int g_shared_refs;

static VkResult shared_create(const VkInstanceCreateInfo* ci, VkInstance* inst) {
    const char* engine = ci->pApplicationInfo && ci->pApplicationInfo->pEngineName ? ci->pApplicationInfo->pEngineName : "";
    pthread_mutex_lock(&g_disp_mtx);
    if (g_shared) {
        *inst = g_shared;
        g_shared_refs++;
        LOG("vkCreateInstance motor \"%s\": instância compartilhada %p (refs %d)", engine, (void*)g_shared, g_shared_refs);
        pthread_mutex_unlock(&g_disp_mtx);
        return VK_SUCCESS;
    }
    PFN_vkEnumerateInstanceExtensionProperties en = REAL(NULL, vkEnumerateInstanceExtensionProperties);
    uint32_t n = 0;
    en(NULL, &n, NULL);
    VkExtensionProperties* all = calloc(n ? n : 1, sizeof(*all));
    en(NULL, &n, all);
    const char** exts = calloc(n ? n : 1, sizeof(char*));
    for (uint32_t i = 0; i < n; i++) exts[i] = all[i].extensionName;
    uint32_t ver = VK_API_VERSION_1_1;
    PFN_vkEnumerateInstanceVersion ev = REAL(NULL, vkEnumerateInstanceVersion);
    if (ev) ev(&ver);
    VkApplicationInfo app = ci->pApplicationInfo ? *ci->pApplicationInfo
                                                 : (VkApplicationInfo){VK_STRUCTURE_TYPE_APPLICATION_INFO};
    if (app.apiVersion < ver) app.apiVersion = ver;
    VkInstanceCreateInfo c = *ci;
    c.pApplicationInfo = &app;
    c.enabledExtensionCount = n;
    c.ppEnabledExtensionNames = exts;
    VkResult r = REAL(NULL, vkCreateInstance)(&c, NULL, inst);
    LOG("vkCreateInstance motor \"%s\": instância compartilhada NOVA -> %d (%p, %u extensões, versão 0x%x)", engine, r,
        r == VK_SUCCESS ? (void*)*inst : NULL, n, app.apiVersion);
    if (r == VK_SUCCESS) {
        g_shared = *inst;
        g_shared_refs = 1;
        g_inst = *inst;
        uint32_t ngpu = 1, nd = 0;
        VkPhysicalDevice gpu;
        if (REAL(*inst, vkEnumeratePhysicalDevices)(*inst, &ngpu, &gpu) >= 0 && ngpu)
            REAL(*inst, vkGetPhysicalDeviceDisplayPropertiesKHR)(gpu, &nd, NULL);
        LOG("sonda: instância compartilhada nasce vendo %u display(s)", nd);
    }
    free(exts);
    free(all);
    pthread_mutex_unlock(&g_disp_mtx);
    return r;
}

static VkResult VKAPI_CALL b_CreateInstance(const VkInstanceCreateInfo* ci, const VkAllocationCallbacks* a,
                                            VkInstance* inst) {
    if (!load_real()) return VK_ERROR_INITIALIZATION_FAILED;
    const char* pol0 = getenv("VKBRIDGE_DISPLAY");
    if (pol0 && !strcmp(pol0, "shared")) return shared_create(ci, inst);
    VkInstanceCreateInfo c = *ci;
    const char** exts = calloc(ci->enabledExtensionCount + 2, sizeof(char*));
    uint32_t n = 0;
    int display = 0, xlib = 0;
    for (uint32_t i = 0; i < ci->enabledExtensionCount; i++) {
        const char* e = ci->ppEnabledExtensionNames[i];
        if (!strcmp(e, XLIB_EXT)) { xlib = 1; continue; }
        if (!strcmp(e, VK_KHR_DISPLAY_EXTENSION_NAME)) display = 1;
        exts[n++] = e;
    }
    // Na libmali do RK3562 a 1ª instância com VK_KHR_display vira dona da tela (DRM master) e as criadas enquanto ela
    // vive veem 0 displays (experiments/2026-12-01-vkdisplay/vkdisp2.c). Com várias instâncias no processo (Wine:
    // wined3d, vkd3d, swapchain), só a que vai criar a superfície pode levar VK_KHR_display.
    //   VKBRIDGE_DISPLAY=all   em todas (comportamento antigo, NSMBW)
    //   VKBRIDGE_DISPLAY=xlib  só nas que pedem VK_KHR_xlib_surface (padrão)
    //   VKBRIDGE_SKIP_ENGINES  motores (pEngineName, separados por vírgula) que nunca levam
    const char* engine = ci->pApplicationInfo && ci->pApplicationInfo->pEngineName ? ci->pApplicationInfo->pEngineName : "";
    const char* appn = ci->pApplicationInfo && ci->pApplicationInfo->pApplicationName ? ci->pApplicationInfo->pApplicationName : "";
    //   VKBRIDGE_DISPLAY=first como xlib, mas só uma instância viva por vez (a dona é liberada no vkDestroyInstance).
    //                          O Animal Well cria duas instâncias vkd3d quase juntas, em threads diferentes.
    const char* pol = getenv("VKBRIDGE_DISPLAY");
    int first = pol && !strcmp(pol, "first");
    int want = (pol && !strcmp(pol, "all")) ? 1 : xlib;
    const char* skip = getenv("VKBRIDGE_SKIP_ENGINES");
    if (want && skip && *engine) {
        char buf[256];
        snprintf(buf, sizeof buf, ",%s,", skip);
        char key[128];
        snprintf(key, sizeof key, ",%s,", engine);
        if (strstr(buf, key)) want = 0;
    }
    if (first) pthread_mutex_lock(&g_disp_mtx);   // segura até a instância existir: a outra thread espera
    if (first && want && g_disp_owner) {
        LOG("vkCreateInstance: display recusado (a instância %p já tem a tela)", (void*)g_disp_owner);
        want = 0;
    }
    if (want && !display) exts[n++] = VK_KHR_DISPLAY_EXTENSION_NAME;
    c.enabledExtensionCount = n;
    c.ppEnabledExtensionNames = exts;
    LOG("vkCreateInstance app \"%s\" motor \"%s\": xlib %d, display %s", appn, engine, xlib, want || display ? "sim" : "não");
    for (uint32_t i = 0; i < n; i++) LOG("  extensão de instância: %s", exts[i]);
    VkResult r = REAL(NULL, vkCreateInstance)(&c, a, inst);
    LOG("vkCreateInstance -> %d (instância %p)", r, r == VK_SUCCESS && inst ? (void*)*inst : NULL);
    if (r == VK_SUCCESS && inst) g_inst = *inst;   /* Animal Well: para os repasses por dlsym */
    if (r == VK_SUCCESS && inst && (want || display)) {
        if (first) g_disp_owner = *inst;
        // sonda: a instância vê a tela logo ao nascer? (separa "perdeu na criação" de "perdeu depois")
        uint32_t ngpu = 1, nd = 0;
        VkPhysicalDevice gpu;
        if (REAL(*inst, vkEnumeratePhysicalDevices)(*inst, &ngpu, &gpu) >= 0 && ngpu)
            REAL(*inst, vkGetPhysicalDeviceDisplayPropertiesKHR)(gpu, &nd, NULL);
        LOG("sonda: instância %p nasce vendo %u display(s)", (void*)*inst, nd);
    }
    if (first) pthread_mutex_unlock(&g_disp_mtx);
    free(exts);
    return r;
}

static void VKAPI_CALL b_DestroyInstance(VkInstance inst, const VkAllocationCallbacks* a) {
    pthread_mutex_lock(&g_disp_mtx);
    if (inst && inst == g_shared) {
        if (--g_shared_refs > 0) {
            LOG("vkDestroyInstance: compartilhada %p continua (refs %d)", (void*)inst, g_shared_refs);
            pthread_mutex_unlock(&g_disp_mtx);
            return;
        }
        LOG("vkDestroyInstance: compartilhada %p destruída", (void*)inst);
        g_shared = VK_NULL_HANDLE;
        a = NULL;
    }
    if (inst && inst == g_disp_owner) {
        LOG("vkDestroyInstance: a dona da tela %p foi destruída", (void*)inst);
        g_disp_owner = VK_NULL_HANDLE;
    }
    PFN_vkDestroyInstance fn = REAL(inst, vkDestroyInstance);
    if (fn) fn(inst, a);
    if (inst == g_inst) g_inst = VK_NULL_HANDLE;
    pthread_mutex_unlock(&g_disp_mtx);
}

static VkSurfaceTransformFlagBitsKHR wanted_transform(void) {
    const char* r = getenv("VKBRIDGE_ROTATE");
    int deg = r ? atoi(r) : 0;
    switch (deg) {
    case 90: return VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR;
    case 180: return VK_SURFACE_TRANSFORM_ROTATE_180_BIT_KHR;
    case 270: return VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR;
    default: return VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    }
}

static VkResult VKAPI_CALL b_CreateXlibSurfaceKHR(VkInstance inst, const VkXlibSurfaceCreateInfoKHR* ci,
                                                  const VkAllocationCallbacks* a, VkSurfaceKHR* surface) {
    (void)ci;
    uint32_t ngpu = 0;
    REAL(inst, vkEnumeratePhysicalDevices)(inst, &ngpu, NULL);
    if (!ngpu) return VK_ERROR_INITIALIZATION_FAILED;
    VkPhysicalDevice* gpus = calloc(ngpu, sizeof(*gpus));
    REAL(inst, vkEnumeratePhysicalDevices)(inst, &ngpu, gpus);
    VkPhysicalDevice gpu = gpus[0];
    free(gpus);

    uint32_t ndisp = 0;
    REAL(inst, vkGetPhysicalDeviceDisplayPropertiesKHR)(gpu, &ndisp, NULL);
    if (!ndisp) {
        fprintf(stderr, "[vkbridge] nenhum display em VK_KHR_display (instância %p; outra instância com a tela?)\n", (void*)inst);
        return VK_ERROR_INITIALIZATION_FAILED;
    }
    VkDisplayPropertiesKHR* disps = calloc(ndisp, sizeof(*disps));
    REAL(inst, vkGetPhysicalDeviceDisplayPropertiesKHR)(gpu, &ndisp, disps);
    VkDisplayPropertiesKHR dp = disps[0];
    free(disps);
    LOG("display: %s %ux%u transformações 0x%x", dp.displayName ? dp.displayName : "?",
        dp.physicalResolution.width, dp.physicalResolution.height, dp.supportedTransforms);

    uint32_t nmode = 0;
    REAL(inst, vkGetDisplayModePropertiesKHR)(gpu, dp.display, &nmode, NULL);
    if (!nmode) return VK_ERROR_INITIALIZATION_FAILED;
    VkDisplayModePropertiesKHR* modes = calloc(nmode, sizeof(*modes));
    REAL(inst, vkGetDisplayModePropertiesKHR)(gpu, dp.display, &nmode, modes);
    unsigned ww = 0, wh = 0;
    if (getenv("VKBRIDGE_MODE")) sscanf(getenv("VKBRIDGE_MODE"), "%ux%u", &ww, &wh);
    VkDisplayModePropertiesKHR mode = modes[0];
    for (uint32_t i = 0; i < nmode; i++) {
        VkDisplayModeParametersKHR p = modes[i].parameters;
        LOG("modo %u: %ux%u @ %u mHz", i, p.visibleRegion.width, p.visibleRegion.height, p.refreshRate);
        if (ww && p.visibleRegion.width == ww && p.visibleRegion.height == wh) mode = modes[i];
    }
    free(modes);

    uint32_t nplane = 0;
    REAL(inst, vkGetPhysicalDeviceDisplayPlanePropertiesKHR)(gpu, &nplane, NULL);
    VkDisplayPlanePropertiesKHR* planes = calloc(nplane ? nplane : 1, sizeof(*planes));
    REAL(inst, vkGetPhysicalDeviceDisplayPlanePropertiesKHR)(gpu, &nplane, planes);
    int plane = -1;
    for (uint32_t i = 0; i < nplane && plane < 0; i++) {
        if (planes[i].currentDisplay != VK_NULL_HANDLE && planes[i].currentDisplay != dp.display) continue;
        uint32_t nsup = 0;
        REAL(inst, vkGetDisplayPlaneSupportedDisplaysKHR)(gpu, i, &nsup, NULL);
        VkDisplayKHR* sup = calloc(nsup ? nsup : 1, sizeof(*sup));
        REAL(inst, vkGetDisplayPlaneSupportedDisplaysKHR)(gpu, i, &nsup, sup);
        for (uint32_t j = 0; j < nsup; j++)
            if (sup[j] == dp.display) plane = (int)i;
        free(sup);
    }
    uint32_t stack = plane >= 0 ? planes[plane].currentStackIndex : 0;
    free(planes);
    if (plane < 0) {
        fprintf(stderr, "[vkbridge] nenhum plano serve o display\n");
        return VK_ERROR_INITIALIZATION_FAILED;
    }

    VkDisplayPlaneCapabilitiesKHR caps;
    REAL(inst, vkGetDisplayPlaneCapabilitiesKHR)(gpu, mode.displayMode, (uint32_t)plane, &caps);
    VkDisplayPlaneAlphaFlagBitsKHR alpha = VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR;
    if (!(caps.supportedAlpha & alpha)) alpha = VK_DISPLAY_PLANE_ALPHA_GLOBAL_BIT_KHR;

    VkSurfaceTransformFlagBitsKHR tr = wanted_transform();
    if (!(dp.supportedTransforms & tr)) {
        LOG("transformação 0x%x não aceita pelo display; usando identidade", tr);
        tr = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    }

    VkDisplaySurfaceCreateInfoKHR dci = {
        .sType = VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR,
        .displayMode = mode.displayMode,
        .planeIndex = (uint32_t)plane,
        .planeStackIndex = stack,
        .transform = tr,
        .globalAlpha = 1.0f,
        .alphaMode = alpha,
        .imageExtent = mode.parameters.visibleRegion,
    };
    VkResult r = REAL(inst, vkCreateDisplayPlaneSurfaceKHR)(inst, &dci, a, surface);
    LOG("superfície de display %ux%u plano %d transf 0x%x -> %d", dci.imageExtent.width,
        dci.imageExtent.height, plane, tr, r);
    return r;
}

// O Dawn usa 2 imagens no modo FIFO (o único do painel) quando a superfície aceita 2: com vsync e
// buffer duplo, um quadro que passa de 16,6 ms espera o retraço inteiro seguinte e o acquire segura
// a thread gráfica. Pedir no mínimo 3 (VKBRIDGE_MIN_IMAGES) dá buffer triplo.
static VkResult VKAPI_CALL b_GetPhysicalDeviceSurfaceCapabilitiesKHR(VkPhysicalDevice gpu, VkSurfaceKHR s,
                                                                     VkSurfaceCapabilitiesKHR* caps) {
    static PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR real;
    if (!real) real = (PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR)g_gipa(g_inst, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
    VkResult r = real(gpu, s, caps);
    if (r == VK_SUCCESS && caps) {
        const char* e = getenv("VKBRIDGE_MIN_IMAGES");
        uint32_t want = e ? (uint32_t)atoi(e) : 3;
        uint32_t before = caps->minImageCount;
        if (want > caps->minImageCount && (caps->maxImageCount == 0 || want <= caps->maxImageCount))
            caps->minImageCount = want;
        static int logged;
        if (!logged++) LOG("imagens da superfície: min %u -> %u (max %u)", before, caps->minImageCount, caps->maxImageCount);
    }
    return r;
}

static VkBool32 VKAPI_CALL b_GetPhysicalDeviceXlibPresentationSupportKHR(VkPhysicalDevice gpu, uint32_t q,
                                                                         Display* d, VisualID v) {
    (void)gpu; (void)q; (void)d; (void)v;
    return VK_TRUE;
}

// Animal Well (Wine 9, wined3d em Vulkan): o adaptador do wined3d exige VK_EXT_vertex_attribute_divisor, que o
// Mali-G52 (g29p1) não tem. No D3D12 o wined3d só monta a fábrica DXGI; quem desenha é o vkd3d. A ponte anuncia a
// extensão (VKBRIDGE_FAKE_DIVISOR=0 desliga) e a retira, com a estrutura de recursos dela, ao criar o dispositivo.
#define DIVISOR_EXT "VK_EXT_vertex_attribute_divisor"
static int fake_divisor(void) {
    const char* e = getenv("VKBRIDGE_FAKE_DIVISOR");
    return !e || atoi(e);
}

static VkResult VKAPI_CALL b_EnumerateDeviceExtensionProperties(VkPhysicalDevice gpu, const char* layer,
                                                                uint32_t* count, VkExtensionProperties* props) {
    PFN_vkEnumerateDeviceExtensionProperties fn =
        (PFN_vkEnumerateDeviceExtensionProperties)dlsym(g_real, "vkEnumerateDeviceExtensionProperties");
    if (layer || !fake_divisor()) return fn(gpu, layer, count, props);
    uint32_t n = 0;
    VkResult r = fn(gpu, NULL, &n, NULL);
    if (r != VK_SUCCESS) return r;
    VkExtensionProperties* all = calloc(n + 1, sizeof(*all));
    r = fn(gpu, NULL, &n, all);
    int has = 0;
    for (uint32_t i = 0; i < n; i++)
        if (!strcmp(all[i].extensionName, DIVISOR_EXT)) has = 1;
    if (!has) {
        strcpy(all[n].extensionName, DIVISOR_EXT);
        all[n].specVersion = 3;
        n++;
    }
    if (!props) {
        *count = n;
    } else {
        uint32_t c = *count < n ? *count : n;
        memcpy(props, all, c * sizeof(*all));
        r = c < n ? VK_INCOMPLETE : VK_SUCCESS;
        *count = c;
    }
    free(all);
    return r;
}

static VkResult VKAPI_CALL b_CreateDevice(VkPhysicalDevice gpu, const VkDeviceCreateInfo* ci,
                                          const VkAllocationCallbacks* a, VkDevice* dev) {
    PFN_vkCreateDevice fn = (PFN_vkCreateDevice)dlsym(g_real, "vkCreateDevice");
    VkDeviceCreateInfo c = *ci;
    const char** exts = calloc(ci->enabledExtensionCount + 1, sizeof(char*));
    uint32_t n = 0;
    for (uint32_t i = 0; i < ci->enabledExtensionCount; i++) {
        if (!strcmp(ci->ppEnabledExtensionNames[i], DIVISOR_EXT)) { LOG("vkCreateDevice: retirada %s", DIVISOR_EXT); continue; }
        exts[n++] = ci->ppEnabledExtensionNames[i];
    }
    c.enabledExtensionCount = n;
    c.ppEnabledExtensionNames = exts;
    // desliga VkPhysicalDeviceVertexAttributeDivisorFeaturesEXT da cadeia pNext só durante a chamada
    VkBaseOutStructure* prev = (VkBaseOutStructure*)&c;
    VkBaseOutStructure* cut = NULL;
    for (VkBaseOutStructure* s = (VkBaseOutStructure*)c.pNext; s; prev = s, s = s->pNext)
        if (s->sType == VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ATTRIBUTE_DIVISOR_FEATURES_EXT) { cut = s; break; }
    if (cut) { prev->pNext = cut->pNext; LOG("vkCreateDevice: retirada a estrutura de recursos do divisor"); }
    VkResult r = fn(gpu, &c, a, dev);
    if (cut) prev->pNext = cut;   // devolve a cadeia do chamador como estava
    LOG("vkCreateDevice -> %d (%u extensões)", r, n);
    free(exts);
    return r;
}

// Contadores de apresentação (diagnóstico da tela preta): swapchain criada, imagens adquiridas, quadros apresentados.
static PFN_vkCreateSwapchainKHR r_CreateSwapchain;
static PFN_vkAcquireNextImageKHR r_Acquire;
static PFN_vkQueuePresentKHR r_Present;
static PFN_vkGetDeviceProcAddr r_gdpa;
static unsigned long g_npresent, g_nacquire;

static VkResult VKAPI_CALL b_CreateSwapchainKHR(VkDevice d, const VkSwapchainCreateInfoKHR* ci,
                                                const VkAllocationCallbacks* a, VkSwapchainKHR* sc) {
    VkResult r = r_CreateSwapchain(d, ci, a, sc);
    LOG("vkCreateSwapchainKHR dev %p superfície 0x%llx %ux%u fmt %d imagens %u modo %d antiga 0x%llx -> %d (0x%llx)",
        (void*)d, (unsigned long long)ci->surface, ci->imageExtent.width, ci->imageExtent.height, ci->imageFormat,
        ci->minImageCount, ci->presentMode, (unsigned long long)ci->oldSwapchain, r,
        r == VK_SUCCESS ? (unsigned long long)*sc : 0ULL);
    return r;
}
static VkResult VKAPI_CALL b_AcquireNextImageKHR(VkDevice d, VkSwapchainKHR sc, uint64_t t, VkSemaphore s,
                                                 VkFence f, uint32_t* idx) {
    VkResult r = r_Acquire(d, sc, t, s, f, idx);
    unsigned long n = __atomic_add_fetch(&g_nacquire, 1, __ATOMIC_RELAXED);
    if (n <= 5 || r < 0 || !(n % 120)) LOG("vkAcquireNextImageKHR #%lu sc 0x%llx -> %d (img %u)", n,
                                          (unsigned long long)sc, r, idx ? *idx : 99);
    return r;
}
static VkResult VKAPI_CALL b_QueuePresentKHR(VkQueue q, const VkPresentInfoKHR* pi) {
    VkResult r = r_Present(q, pi);
    unsigned long n = __atomic_add_fetch(&g_npresent, 1, __ATOMIC_RELAXED);
    if (n <= 5 || r < 0 || !(n % 120)) LOG("vkQueuePresentKHR #%lu sc 0x%llx -> %d", n,
                                          pi->swapchainCount ? (unsigned long long)pi->pSwapchains[0] : 0ULL, r);
    return r;
}

static PFN_vkVoidFunction VKAPI_CALL b_GetDeviceProcAddr(VkDevice d, const char* name) {
    if (!r_gdpa) r_gdpa = (PFN_vkGetDeviceProcAddr)dlsym(g_real, "vkGetDeviceProcAddr");
    PFN_vkVoidFunction f = r_gdpa(d, name);
    if (!f) return f;
    if (!strcmp(name, "vkGetDeviceProcAddr")) return (PFN_vkVoidFunction)b_GetDeviceProcAddr;
    if (!strcmp(name, "vkCreateSwapchainKHR")) { r_CreateSwapchain = (PFN_vkCreateSwapchainKHR)f; return (PFN_vkVoidFunction)b_CreateSwapchainKHR; }
    if (!strcmp(name, "vkAcquireNextImageKHR")) { r_Acquire = (PFN_vkAcquireNextImageKHR)f; return (PFN_vkVoidFunction)b_AcquireNextImageKHR; }
    if (!strcmp(name, "vkQueuePresentKHR")) { r_Present = (PFN_vkQueuePresentKHR)f; return (PFN_vkVoidFunction)b_QueuePresentKHR; }
    return f;
}

EXPORT PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance inst, const char* name) {
    if (!load_real()) return NULL;
    if (!strcmp(name, "vkGetInstanceProcAddr")) return (PFN_vkVoidFunction)vkGetInstanceProcAddr;
    if (!strcmp(name, "vkEnumerateDeviceExtensionProperties"))
        return (PFN_vkVoidFunction)b_EnumerateDeviceExtensionProperties;
    if (!strcmp(name, "vkCreateDevice")) return (PFN_vkVoidFunction)b_CreateDevice;
    if (!strcmp(name, "vkEnumerateInstanceExtensionProperties"))
        return (PFN_vkVoidFunction)b_EnumerateInstanceExtensionProperties;
    if (!strcmp(name, "vkCreateInstance")) return (PFN_vkVoidFunction)b_CreateInstance;
    if (!strcmp(name, "vkDestroyInstance")) return (PFN_vkVoidFunction)b_DestroyInstance;
    if (!strcmp(name, "vkGetDeviceProcAddr") || !strcmp(name, "vkCreateSwapchainKHR") ||
        !strcmp(name, "vkAcquireNextImageKHR") || !strcmp(name, "vkQueuePresentKHR")) {
        PFN_vkVoidFunction f = g_gipa(inst, name);
        if (!f) f = (PFN_vkVoidFunction)dlsym(g_real, name);
        if (!f) return NULL;
        if (!strcmp(name, "vkGetDeviceProcAddr")) { r_gdpa = (PFN_vkGetDeviceProcAddr)f; return (PFN_vkVoidFunction)b_GetDeviceProcAddr; }
        if (!strcmp(name, "vkCreateSwapchainKHR")) { r_CreateSwapchain = (PFN_vkCreateSwapchainKHR)f; return (PFN_vkVoidFunction)b_CreateSwapchainKHR; }
        if (!strcmp(name, "vkAcquireNextImageKHR")) { r_Acquire = (PFN_vkAcquireNextImageKHR)f; return (PFN_vkVoidFunction)b_AcquireNextImageKHR; }
        r_Present = (PFN_vkQueuePresentKHR)f;
        return (PFN_vkVoidFunction)b_QueuePresentKHR;
    }
    if (!strcmp(name, "vkCreateXlibSurfaceKHR")) return (PFN_vkVoidFunction)b_CreateXlibSurfaceKHR;
    if (!strcmp(name, "vkGetPhysicalDeviceXlibPresentationSupportKHR"))
        return (PFN_vkVoidFunction)b_GetPhysicalDeviceXlibPresentationSupportKHR;
    if (!strcmp(name, "vkGetPhysicalDeviceSurfaceCapabilitiesKHR")) {
        if (inst) g_inst = inst;
        return (PFN_vkVoidFunction)b_GetPhysicalDeviceSurfaceCapabilitiesKHR;
    }
    return g_gipa(inst, name);
}

// Quem faz dlsym direto destes também passa pela ponte.
EXPORT VkResult VKAPI_CALL vkEnumerateInstanceExtensionProperties(const char* l, uint32_t* c,
                                                                  VkExtensionProperties* p) {
    return b_EnumerateInstanceExtensionProperties(l, c, p);
}
EXPORT VkResult VKAPI_CALL vkCreateInstance(const VkInstanceCreateInfo* ci, const VkAllocationCallbacks* a,
                                            VkInstance* i) {
    return b_CreateInstance(ci, a, i);
}
EXPORT VkResult VKAPI_CALL vkEnumerateInstanceVersion(uint32_t* v) {
    if (!load_real()) return VK_ERROR_INITIALIZATION_FAILED;
    PFN_vkEnumerateInstanceVersion fn = REAL(NULL, vkEnumerateInstanceVersion);
    if (!fn) { *v = VK_API_VERSION_1_0; return VK_SUCCESS; }
    return fn(v);
}
EXPORT VkResult VKAPI_CALL vkEnumerateInstanceLayerProperties(uint32_t* c, VkLayerProperties* p) {
    if (!load_real()) return VK_ERROR_INITIALIZATION_FAILED;
    return REAL(NULL, vkEnumerateInstanceLayerProperties)(c, p);
}

// Animal Well (Wine 9 winex11 sob box64): o winex11 faz dlsym direto de várias funções da libvulkan.
// Repasses gerados por mkexports.py para todas as exportadas pela libvulkan real.
#include "vkexports.inc"
