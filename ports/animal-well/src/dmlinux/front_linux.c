// dmlinux: front end do host do DroidPlay Core num console Linux sem compositor (dArkOS, KMS/DRM).
//   Imagem: Vulkan no dispositivo do replay NVN (gfx_vk.c), superfície direto no painel por VK_KHR_display (uma instância só: na libmali
//   só a instância que pega a tela a enxerga, ver port-knowledge/entries/vulkan-display-uma-instancia.md). A última textura de janela que
//   o jogo apresentou é copiada (blit) para a swapchain, escalada com a proporção mantida, sobre preto — como front_android.c frame_draw.
//   Controle: evdev do controle embutido (DM_EVDEV, padrão: o primeiro "*joystick*"), botões pela posição do Switch. Select+Start encerra.
//   O guest roda na thread que chamou front_run; a apresentação e o controle em threads próprias.
#include "dm.h"
#include "front.h"
#include "dm_input.h"
#include "nvn_obj.h"
#include "gfx_vk.h"
#include <dirent.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <linux/input.h>
#include <signal.h>
#include <stdatomic.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <poll.h>
#include <errno.h>
#include <unistd.h>
#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <time.h>

static _Atomic uint64_t g_frames;      // apresentações do jogo (front_android_present)
static _Atomic int g_run = 1;
static int g_window;                   // 1: a superfície do painel existe

// ---------- front.h ----------
void *front_metal_layer(void) { return NULL; }
int front_has_window(void) { return getenv("DM_NO_WINDOW") ? 0 : 1; }
int front_screen_max_fps(void) { return 60; }
int front_ctrl_support(int min, int max) { (void)min; (void)max; return -1; }
void front_screen_match(int fps) { (void)fps; }
void front_progress(const char *title, long done, long total) { if (title) LOG("progress: %s %ld / %ld", title, done, total); }
int front_text_input(const char *title, const char *sub, const char *guide, const char *initial, int max_chars, char *out, int out_cap) {
    (void)title; (void)sub; (void)guide; (void)initial; (void)max_chars; (void)out; (void)out_cap; return -1; }
void front_android_present(const tex_t *t, const int crop[4]) { (void)t; (void)crop; atomic_fetch_add(&g_frames, 1); }
uint64_t front_vsync(uint64_t *refresh) { *refresh = 0; return 0; }

// ---------- Vulkan: painel por VK_KHR_display ----------
static VkInstance g_inst; static VkPhysicalDevice g_pd; static VkDevice g_dev; static VkQueue g_q; static uint32_t g_qf;
static VkSurfaceKHR g_surf; static VkSwapchainKHR g_sc; static VkImage g_img[8]; static uint32_t g_nimg; static VkFormat g_fmt; static VkExtent2D g_ext;
static VkColorSpaceKHR g_cs; static VkSurfaceFormatKHR g_fm[32]; static uint32_t g_nf;
static VkCommandPool g_cpool; static VkCommandBuffer g_cb; static VkFence g_fence; static VkSemaphore g_acq, g_done;
static uint64_t g_qmu_ns, g_lock_ns, nper;   // medição: tempo com o qmu do replay preso (submit+present) e com o quadro do jogo preso (present inteiro)
static int g_srgb;   // a swapchain está em sRGB (segue o formato do quadro do jogo, como sc_encoding do front Android)
#define VKC(x) do { VkResult r_ = (x); if (r_ != VK_SUCCESS) { LOG("[RED] [front] %s = %s", #x, vk_result_str(r_)); return 0; } } while (0)

static PFN_vkGetInstanceProcAddr gipa(void) {
    static PFN_vkGetInstanceProcAddr g;
    if (!g) { void *l = dlopen("libvulkan.so.1", RTLD_NOW | RTLD_LOCAL); if (l) g = (PFN_vkGetInstanceProcAddr)dlsym(l, "vkGetInstanceProcAddr"); }
    return g;
}
#define IFN(f) PFN_##f f = (PFN_##f)gipa()(g_inst, #f)

static int display_surface(void) {
    IFN(vkGetPhysicalDeviceDisplayPropertiesKHR); IFN(vkGetDisplayModePropertiesKHR); IFN(vkGetPhysicalDeviceDisplayPlanePropertiesKHR);
    IFN(vkGetDisplayPlaneSupportedDisplaysKHR); IFN(vkCreateDisplayPlaneSurfaceKHR);
    if (!vkGetPhysicalDeviceDisplayPropertiesKHR || !vkCreateDisplayPlaneSurfaceKHR) { LOG("[RED] [front] sem VK_KHR_display na instância"); return 0; }
    uint32_t nd = 0; vkGetPhysicalDeviceDisplayPropertiesKHR(g_pd, &nd, NULL);
    if (!nd) { LOG("[RED] [front] 0 displays: outro processo segura a tela (EmulationStation?) ou outra instância Vulkan pegou o painel"); return 0; }
    VkDisplayPropertiesKHR dp[4]; if (nd > 4) nd = 4; vkGetPhysicalDeviceDisplayPropertiesKHR(g_pd, &nd, dp);
    VkDisplayKHR disp = dp[0].display;
    uint32_t nm = 0; vkGetDisplayModePropertiesKHR(g_pd, disp, &nm, NULL);
    VkDisplayModePropertiesKHR mp[16]; if (nm > 16) nm = 16; vkGetDisplayModePropertiesKHR(g_pd, disp, &nm, mp);
    if (!nm) { LOG("[RED] [front] display sem modos"); return 0; }
    uint32_t best = 0;   // o maior, e entre iguais o de taxa mais perto de 60 Hz
    for (uint32_t i = 1; i < nm; i++) {
        VkDisplayModeParametersKHR a = mp[i].parameters, b = mp[best].parameters;
        uint64_t sa = (uint64_t)a.visibleRegion.width * a.visibleRegion.height, sb = (uint64_t)b.visibleRegion.width * b.visibleRegion.height;
        if (sa > sb || (sa == sb && labs((long)a.refreshRate - 60000) < labs((long)b.refreshRate - 60000))) best = i;
    }
    uint32_t np = 0; vkGetPhysicalDeviceDisplayPlanePropertiesKHR(g_pd, &np, NULL);
    uint32_t plane = UINT32_MAX;
    for (uint32_t p = 0; p < np && plane == UINT32_MAX; p++) {
        uint32_t n = 0; vkGetDisplayPlaneSupportedDisplaysKHR(g_pd, p, &n, NULL);
        VkDisplayKHR ds[8]; if (n > 8) n = 8; vkGetDisplayPlaneSupportedDisplaysKHR(g_pd, p, &n, ds);
        for (uint32_t i = 0; i < n; i++) if (ds[i] == disp) { plane = p; break; }
    }
    if (plane == UINT32_MAX) { LOG("[RED] [front] nenhum plano mostra o display"); return 0; }
    VkExtent2D ext = mp[best].parameters.visibleRegion;
    VkDisplaySurfaceCreateInfoKHR si = {.sType = VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR, .displayMode = mp[best].displayMode, .planeIndex = plane,
        .transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR, .alphaMode = VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR, .imageExtent = ext};
    VKC(vkCreateDisplayPlaneSurfaceKHR(g_inst, &si, NULL, &g_surf));
    LOG("[front] painel %s: %ux%u a %.2f Hz, plano %u (%u modos)", dp[0].displayName ? dp[0].displayName : "?", ext.width, ext.height,
        mp[best].parameters.refreshRate / 1000.0, plane, nm);
    return 1;
}

static int swapchain_make(void) {
    VkBool32 ok = 0; vkGetPhysicalDeviceSurfaceSupportKHR(g_pd, g_qf, g_surf, &ok);
    if (!ok) { LOG("[RED] [front] a fila não apresenta nesta superfície"); return 0; }
    VkSurfaceCapabilitiesKHR cap; VKC(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g_pd, g_surf, &cap));
    g_nf = 32; vkGetPhysicalDeviceSurfaceFormatsKHR(g_pd, g_surf, &g_nf, g_fm);
    g_fmt = g_fm[0].format; g_cs = g_fm[0].colorSpace;
    for (uint32_t i = 0; i < g_nf; i++) {
        VkFormat f = g_fm[i].format;
        int srgb = f == VK_FORMAT_B8G8R8A8_SRGB || f == VK_FORMAT_R8G8B8A8_SRGB;
        int unorm = f == VK_FORMAT_B8G8R8A8_UNORM || f == VK_FORMAT_R8G8B8A8_UNORM;
        if ((g_srgb && srgb) || (!g_srgb && unorm)) { g_fmt = f; g_cs = g_fm[i].colorSpace; break; }
    }
    g_ext = cap.currentExtent.width != 0xFFFFFFFFu ? cap.currentExtent : cap.minImageExtent;
    // Modo de apresentação: DM_FRONT_PRESENT=fifo (padrão) | mailbox | immediate. No KMS o present FIFO pode bloquear até o vblank com o qmu do
    // replay preso (ninguém submete nesse tempo); mailbox/immediate testam isso. Cai para FIFO se o driver não oferecer o pedido.
    VkPresentModeKHR pm = VK_PRESENT_MODE_FIFO_KHR;
    { IFN(vkGetPhysicalDeviceSurfacePresentModesKHR); VkPresentModeKHR m[8]; uint32_t nm = 8; char have[80] = ""; size_t hk = 0;
      if (vkGetPhysicalDeviceSurfacePresentModesKHR) vkGetPhysicalDeviceSurfacePresentModesKHR(g_pd, g_surf, &nm, m); else nm = 0;
      for (uint32_t i = 0; i < nm; i++) hk += (size_t)snprintf(have + hk, sizeof have - hk, " %d", (int)m[i]);
      const char *e = getenv("DM_FRONT_PRESENT"); VkPresentModeKHR want = !e ? VK_PRESENT_MODE_FIFO_KHR : !strcmp(e, "mailbox") ? VK_PRESENT_MODE_MAILBOX_KHR :
          !strcmp(e, "immediate") ? VK_PRESENT_MODE_IMMEDIATE_KHR : VK_PRESENT_MODE_FIFO_KHR;
      for (uint32_t i = 0; i < nm; i++) if (m[i] == want) pm = want;
      LOG("[front] modos de apresentação do driver:%s (0 immediate, 1 mailbox, 2 fifo); usando %d", have, (int)pm); }
    VkSwapchainCreateInfoKHR sc = {.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR, .surface = g_surf,
        .minImageCount = cap.minImageCount < 3 && (cap.maxImageCount == 0 || cap.maxImageCount >= 3) ? 3 : cap.minImageCount,
        .imageFormat = g_fmt, .imageColorSpace = g_cs, .imageExtent = g_ext, .imageArrayLayers = 1, .imageUsage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE, .preTransform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR, .compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR,
        .presentMode = pm, .clipped = 1, .oldSwapchain = g_sc};
    VkSwapchainKHR old = g_sc;
    VKC(vkCreateSwapchainKHR(g_dev, &sc, NULL, &g_sc));
    if (old) vkDestroySwapchainKHR(g_dev, old, NULL);
    g_nimg = 8; VKC(vkGetSwapchainImagesKHR(g_dev, g_sc, &g_nimg, g_img));
    LOG("[front] swapchain %ux%u, %u imagens, formato %d (%s)", g_ext.width, g_ext.height, g_nimg, g_fmt, g_srgb ? "sRGB" : "UNORM");
    return 1;
}

// ---------- Painel por DRM/KMS (driver Vulkan sem WSI: Mali-G31 r13 do R36S) ----------
// O quadro do jogo é escalado (blit) numa imagem do tamanho do painel, copiado para um buffer visível ao host e daí para um dumb buffer
// do KMS; dois dumb buffers com page flip. Ioctls do kernel direto (sem libdrm). DM_FRONT_DRM=1 força este caminho num driver com WSI.
static int g_drmfd = -1; static uint32_t g_crtc, g_conn, g_fb[2], g_pitch; static uint8_t *g_dmap[2]; static int g_back; static struct drm_mode_modeinfo g_mode;
static VkImage g_rimg[2]; static VkFormat g_rfmt[2]; static int g_rswz[2];   // [0] UNORM, [1] sRGB; g_rswz: imagem RGBA (troca R/B ao copiar)
static VkBuffer g_rbuf; static VkDeviceMemory g_rbmem; static uint8_t *g_rbptr; static int g_rbcoh; static VkDeviceSize g_rbsize;

static int drm_up(void) {
    const char *dev = getenv("DM_DRM_DEV"); if (!dev || !*dev) dev = "/dev/dri/card0";
    g_drmfd = open(dev, O_RDWR | O_CLOEXEC); if (g_drmfd < 0) { LOG("[RED] [front] DRM: %s não abre (errno %d)", dev, errno); return 0; }
    ioctl(g_drmfd, DRM_IOCTL_SET_MASTER, 0);
    uint32_t conns[16], crtcs[16], encs[16], fbs[16];
    struct drm_mode_card_res res = {0};
    if (ioctl(g_drmfd, DRM_IOCTL_MODE_GETRESOURCES, &res)) { LOG("[RED] [front] DRM: GETRESOURCES errno %d", errno); return 0; }
    if (res.count_connectors > 16) res.count_connectors = 16; if (res.count_crtcs > 16) res.count_crtcs = 16;
    if (res.count_encoders > 16) res.count_encoders = 16; if (res.count_fbs > 16) res.count_fbs = 16;
    res.connector_id_ptr = (uintptr_t)conns; res.crtc_id_ptr = (uintptr_t)crtcs; res.encoder_id_ptr = (uintptr_t)encs; res.fb_id_ptr = (uintptr_t)fbs;
    if (ioctl(g_drmfd, DRM_IOCTL_MODE_GETRESOURCES, &res)) { LOG("[RED] [front] DRM: GETRESOURCES (2) errno %d", errno); return 0; }
    uint32_t enc_id = 0; int found = 0;
    for (uint32_t i = 0; i < res.count_connectors && !found; i++) {
        struct drm_mode_get_connector c = {.connector_id = conns[i]};
        if (ioctl(g_drmfd, DRM_IOCTL_MODE_GETCONNECTOR, &c)) continue;
        if (c.connection != 1 || !c.count_modes) continue;
        struct drm_mode_modeinfo *modes = calloc(c.count_modes, sizeof *modes); uint32_t *ce = calloc(c.count_encoders ? c.count_encoders : 1, 4);
        struct drm_mode_get_connector c2 = {.connector_id = conns[i], .count_modes = c.count_modes, .modes_ptr = (uintptr_t)modes,
                                            .count_encoders = c.count_encoders, .encoders_ptr = (uintptr_t)ce};
        if (!ioctl(g_drmfd, DRM_IOCTL_MODE_GETCONNECTOR, &c2) && c2.count_modes) {
            uint32_t best = 0; for (uint32_t k = 0; k < c2.count_modes && k < c.count_modes; k++) if (modes[k].type & DRM_MODE_TYPE_PREFERRED) { best = k; break; }
            g_mode = modes[best]; g_conn = conns[i]; enc_id = c2.encoder_id ? c2.encoder_id : (c2.count_encoders ? ce[0] : 0); found = 1;
        }
        free(modes); free(ce);
    }
    if (!found) { LOG("[RED] [front] DRM: nenhum conector ligado com modo"); return 0; }
    struct drm_mode_get_encoder e = {.encoder_id = enc_id};
    if (enc_id && !ioctl(g_drmfd, DRM_IOCTL_MODE_GETENCODER, &e) && e.crtc_id) g_crtc = e.crtc_id;
    else for (uint32_t k = 0; k < res.count_crtcs; k++) if (e.possible_crtcs & (1u << k)) { g_crtc = crtcs[k]; break; }
    if (!g_crtc && res.count_crtcs) g_crtc = crtcs[0];
    for (int b = 0; b < 2; b++) {
        struct drm_mode_create_dumb cd = {.width = g_mode.hdisplay, .height = g_mode.vdisplay, .bpp = 32};
        if (ioctl(g_drmfd, DRM_IOCTL_MODE_CREATE_DUMB, &cd)) { LOG("[RED] [front] DRM: CREATE_DUMB errno %d", errno); return 0; }
        struct drm_mode_fb_cmd f = {.width = g_mode.hdisplay, .height = g_mode.vdisplay, .pitch = cd.pitch, .bpp = 32, .depth = 24, .handle = cd.handle};
        if (ioctl(g_drmfd, DRM_IOCTL_MODE_ADDFB, &f)) { LOG("[RED] [front] DRM: ADDFB errno %d", errno); return 0; }
        struct drm_mode_map_dumb md = {.handle = cd.handle};
        if (ioctl(g_drmfd, DRM_IOCTL_MODE_MAP_DUMB, &md)) { LOG("[RED] [front] DRM: MAP_DUMB errno %d", errno); return 0; }
        g_dmap[b] = mmap(NULL, cd.size, PROT_READ | PROT_WRITE, MAP_SHARED, g_drmfd, (off_t)md.offset);
        if (g_dmap[b] == MAP_FAILED) { LOG("[RED] [front] DRM: mmap errno %d", errno); return 0; }
        memset(g_dmap[b], 0, cd.size); g_fb[b] = f.fb_id; g_pitch = cd.pitch;
    }
    struct drm_mode_crtc sc = {.crtc_id = g_crtc, .fb_id = g_fb[0], .set_connectors_ptr = (uintptr_t)&g_conn, .count_connectors = 1, .mode = g_mode, .mode_valid = 1};
    if (ioctl(g_drmfd, DRM_IOCTL_MODE_SETCRTC, &sc)) { LOG("[RED] [front] DRM: SETCRTC errno %d (o EmulationStation segura a tela?)", errno); return 0; }
    g_back = 1; g_ext.width = g_mode.hdisplay; g_ext.height = g_mode.vdisplay;
    LOG("[front] painel por DRM: %ux%u a %u Hz, conector %u, crtc %u, pitch %u", g_mode.hdisplay, g_mode.vdisplay, g_mode.vrefresh, g_conn, g_crtc, g_pitch);
    return 1;
}

static int mem_type(uint32_t bits, VkMemoryPropertyFlags want, VkMemoryPropertyFlags nice) {
    VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(g_pd, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++) if ((bits >> i & 1) && (mp.memoryTypes[i].propertyFlags & (want | nice)) == (want | nice)) return (int)i;
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++) if ((bits >> i & 1) && (mp.memoryTypes[i].propertyFlags & want) == want) return (int)i;
    return -1;
}

static int readback_image(int srgb) {   // imagem do tamanho do painel, destino do blit e origem da cópia para o buffer
    VkFormat cand[2] = {srgb ? VK_FORMAT_B8G8R8A8_SRGB : VK_FORMAT_B8G8R8A8_UNORM, srgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM};
    int k = 0; for (; k < 2; k++) { VkFormatProperties fp; vkGetPhysicalDeviceFormatProperties(g_pd, cand[k], &fp);
        if ((fp.optimalTilingFeatures & VK_FORMAT_FEATURE_BLIT_DST_BIT) && (fp.optimalTilingFeatures & VK_FORMAT_FEATURE_TRANSFER_SRC_BIT_KHR)) break; }
    if (k == 2) k = 0;
    VkImageCreateInfo ic = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = cand[k], .extent = {g_ext.width, g_ext.height, 1},
        .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    VKC(vkCreateImage(g_dev, &ic, NULL, &g_rimg[srgb]));
    VkMemoryRequirements mr; vkGetImageMemoryRequirements(g_dev, g_rimg[srgb], &mr);
    int t = mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0); if (t < 0) t = mem_type(mr.memoryTypeBits, 0, 0);
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size, .memoryTypeIndex = (uint32_t)t};
    VkDeviceMemory m; VKC(vkAllocateMemory(g_dev, &ai, NULL, &m)); VKC(vkBindImageMemory(g_dev, g_rimg[srgb], m, 0));
    g_rfmt[srgb] = cand[k]; g_rswz[srgb] = k == 1;
    LOG("[front] DRM: imagem de leitura %ux%u formato %d (%s)%s", g_ext.width, g_ext.height, cand[k], srgb ? "sRGB" : "UNORM", k == 1 ? ", R/B trocados na cópia" : "");
    return 1;
}

static int readback_up(void) {
    g_rbsize = (VkDeviceSize)g_ext.width * g_ext.height * 4;
    VkBufferCreateInfo bc = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = g_rbsize, .usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE};
    VKC(vkCreateBuffer(g_dev, &bc, NULL, &g_rbuf));
    VkMemoryRequirements mr; vkGetBufferMemoryRequirements(g_dev, g_rbuf, &mr);
    int t = mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, VK_MEMORY_PROPERTY_HOST_CACHED_BIT);
    if (t < 0) { LOG("[RED] [front] DRM: sem memória visível ao host"); return 0; }
    VkPhysicalDeviceMemoryProperties mp; vkGetPhysicalDeviceMemoryProperties(g_pd, &mp);
    g_rbcoh = !!(mp.memoryTypes[t].propertyFlags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VkMemoryAllocateInfo ai = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, .allocationSize = mr.size, .memoryTypeIndex = (uint32_t)t};
    VKC(vkAllocateMemory(g_dev, &ai, NULL, &g_rbmem)); VKC(vkBindBufferMemory(g_dev, g_rbuf, g_rbmem, 0));
    void *p; VKC(vkMapMemory(g_dev, g_rbmem, 0, VK_WHOLE_SIZE, 0, &p)); g_rbptr = p;
    LOG("[front] DRM: buffer de leitura %.1f MB, memória tipo %d (%s%s)", g_rbsize / 1048576.0, t,
        mp.memoryTypes[t].propertyFlags & VK_MEMORY_PROPERTY_HOST_CACHED_BIT ? "cached" : "uncached", g_rbcoh ? ", coherent" : "");
    return readback_image(0);
}

static void drm_flip(void) {
    struct drm_mode_crtc_page_flip pf = {.crtc_id = g_crtc, .fb_id = g_fb[g_back], .flags = DRM_MODE_PAGE_FLIP_EVENT, .user_data = 1};
    if (ioctl(g_drmfd, DRM_IOCTL_MODE_PAGE_FLIP, &pf)) {
        static int n; if (n++ < 3) LOG("[front] DRM: PAGE_FLIP errno %d: SETCRTC no lugar", errno);
        struct drm_mode_crtc sc = {.crtc_id = g_crtc, .fb_id = g_fb[g_back], .set_connectors_ptr = (uintptr_t)&g_conn, .count_connectors = 1, .mode = g_mode, .mode_valid = 1};
        ioctl(g_drmfd, DRM_IOCTL_MODE_SETCRTC, &sc);
    } else {   // espera o flip: o buffer que sai da tela fica livre para o próximo quadro
        struct pollfd pfd = {.fd = g_drmfd, .events = POLLIN};
        if (poll(&pfd, 1, 100) > 0) { char buf[256]; if (read(g_drmfd, buf, sizeof buf) < 0) {} }
    }
    g_back ^= 1;
}

static void present_drm(const vkb_frame *fr) {
    int s = fr && g_srgb; if (!g_rimg[s] && !readback_image(s)) s = 0;
    VkImage img = g_rimg[s];
    vkWaitForFences(g_dev, 1, &g_fence, 1, UINT64_MAX); vkResetFences(g_dev, 1, &g_fence); vkResetCommandBuffer(g_cb, 0);
    VkCommandBufferBeginInfo cbi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    vkBeginCommandBuffer(g_cb, &cbi);
    VkImageMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .srcAccessMask = 0, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = img, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(g_cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    VkClearColorValue black = {{0, 0, 0, 1}}; VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdClearColorImage(g_cb, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &all);
    if (fr) {
        VkMemoryBarrier mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT};
        vkCmdPipelineBarrier(g_cb, VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
        int cw = fr->crop[2] > 0 ? fr->crop[2] : (int)fr->w, ch = fr->crop[3] > 0 ? fr->crop[3] : (int)fr->h;
        double sx = (double)g_ext.width / cw, sy = (double)g_ext.height / ch, sc = sx < sy ? sx : sy;
        int dw = (int)(cw * sc), dh = (int)(ch * sc), dx = ((int)g_ext.width - dw) / 2, dy = ((int)g_ext.height - dh) / 2;
        VkImageBlit bl = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .srcOffsets = {{fr->crop[0], fr->crop[1], 0}, {fr->crop[0] + cw, fr->crop[1] + ch, 1}},
                          .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .dstOffsets = {{dx, dy, 0}, {dx + dw, dy + dh, 1}}};
        if (fr->flip) { bl.srcOffsets[0].y = fr->crop[1] + ch; bl.srcOffsets[1].y = fr->crop[1]; }
        const char *f = getenv("DM_FRONT_FILTER");
        vkCmdBlitImage(g_cb, fr->img, VK_IMAGE_LAYOUT_GENERAL, img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, f && !strcmp(f, "linear") ? VK_FILTER_LINEAR : VK_FILTER_NEAREST);
    }
    b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; b.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT; b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    vkCmdPipelineBarrier(g_cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    VkBufferImageCopy cp = {.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {g_ext.width, g_ext.height, 1}};
    vkCmdCopyImageToBuffer(g_cb, img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, g_rbuf, 1, &cp);
    VkBufferMemoryBarrier bb = {.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_HOST_READ_BIT,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .buffer = g_rbuf, .size = VK_WHOLE_SIZE};
    vkCmdPipelineBarrier(g_cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_HOST_BIT, 0, 0, NULL, 1, &bb, 0, NULL);
    vkEndCommandBuffer(g_cb);
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1, .pCommandBuffers = &g_cb};
    struct timespec q0, q1; clock_gettime(CLOCK_MONOTONIC, &q0);
    pthread_mutex_lock(&vkb()->qmu); vkQueueSubmit(g_q, 1, &si, g_fence); pthread_mutex_unlock(&vkb()->qmu);
    clock_gettime(CLOCK_MONOTONIC, &q1); g_qmu_ns += (uint64_t)((q1.tv_sec - q0.tv_sec) * 1000000000ll + (q1.tv_nsec - q0.tv_nsec));
    vkWaitForFences(g_dev, 1, &g_fence, 1, UINT64_MAX);   // a textura do jogo fica presa até a cópia terminar
    if (!g_rbcoh) { VkMappedMemoryRange mr = {.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, .memory = g_rbmem, .size = VK_WHOLE_SIZE}; vkInvalidateMappedMemoryRanges(g_dev, 1, &mr); }
    uint8_t *dst = g_dmap[g_back]; const uint8_t *src = g_rbptr; size_t row = (size_t)g_ext.width * 4;
    if (!g_rswz[s]) for (uint32_t y = 0; y < g_ext.height; y++) memcpy(dst + (size_t)y * g_pitch, src + y * row, row);
    else for (uint32_t y = 0; y < g_ext.height; y++) { const uint32_t *in = (const uint32_t *)(src + y * row); uint32_t *out = (uint32_t *)(dst + (size_t)y * g_pitch);
        for (uint32_t x = 0; x < g_ext.width; x++) { uint32_t v = in[x]; out[x] = (v & 0xff00ff00u) | (v >> 16 & 0xffu) | (v & 0xffu) << 16; } }
    // captura (kmsgrab não pega o painel do R36S): DM_FRONT_SHOT=<pasta>; criar <pasta>/shot_now grava o quadro em <pasta>/shot-N.bgra (XRGB, largura x altura do painel)
    { static const char *sd; static int init, nshot; if (!init) { init = 1; sd = getenv("DM_FRONT_SHOT"); }
      if (sd && *sd) { char t[600]; snprintf(t, sizeof t, "%s/shot_now", sd);
        if (!access(t, F_OK)) { unlink(t); snprintf(t, sizeof t, "%s/shot-%d.bgra", sd, nshot++); FILE *f = fopen(t, "wb");
            if (f) { for (uint32_t y = 0; y < g_ext.height; y++) fwrite(dst + (size_t)y * g_pitch, 1, row, f); fclose(f); LOG("[front] captura %s (%ux%u)", t, g_ext.width, g_ext.height); } } } }
    drm_flip();
}

static int vk_up(void) {
    vkb_ctx *c = vkb();
    if (!c) { LOG("[RED] [front] sem dispositivo Vulkan"); return 0; }
    g_inst = c->inst; g_pd = c->pd; g_dev = c->dev; g_q = c->q; g_qf = c->qf;
    VkPhysicalDeviceProperties pr; vkGetPhysicalDeviceProperties(g_pd, &pr);
    LOG("[front] vulkan: %s, API %u.%u.%u, BC %d", pr.deviceName, VK_API_VERSION_MAJOR(pr.apiVersion), VK_API_VERSION_MINOR(pr.apiVersion), VK_API_VERSION_PATCH(pr.apiVersion), c->has_bc);
    const char *fd = getenv("DM_FRONT_DRM");
    if (!c->has_surface || !c->has_swapchain || (fd && *fd == '1')) {
        LOG("[front] %s: painel por DRM com leitura do quadro", fd && *fd == '1' ? "DM_FRONT_DRM=1" : "driver sem superfície/swapchain");
        if (!drm_up() || !readback_up()) return 0;
    } else if (!display_surface() || !swapchain_make()) return 0;
    VkCommandPoolCreateInfo pc = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = g_qf};
    VKC(vkCreateCommandPool(g_dev, &pc, NULL, &g_cpool));
    VkCommandBufferAllocateInfo ca = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = g_cpool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    VKC(vkAllocateCommandBuffers(g_dev, &ca, &g_cb));
    VkFenceCreateInfo fc = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO, .flags = VK_FENCE_CREATE_SIGNALED_BIT}; VKC(vkCreateFence(g_dev, &fc, NULL, &g_fence));
    VkSemaphoreCreateInfo sc = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO}; VKC(vkCreateSemaphore(g_dev, &sc, NULL, &g_acq)); VKC(vkCreateSemaphore(g_dev, &sc, NULL, &g_done));
    return 1;
}

// Uma imagem da swapchain: limpa de preto e, com quadro, o blit do recorte do jogo escalado com a proporção mantida (centralizado)
static void present_drm(const vkb_frame *fr);
static void present(const vkb_frame *fr) {
    if (g_drmfd >= 0) { present_drm(fr); return; }
    vkWaitForFences(g_dev, 1, &g_fence, 1, UINT64_MAX);
    uint32_t idx; VkResult r = vkAcquireNextImageKHR(g_dev, g_sc, 100000000ull, g_acq, VK_NULL_HANDLE, &idx);
    if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) { static int n; if (n++ < 5) LOG("[RED] [front] vkAcquireNextImageKHR = %s", vk_result_str(r)); return; }
    vkResetFences(g_dev, 1, &g_fence); vkResetCommandBuffer(g_cb, 0);
    VkCommandBufferBeginInfo cbi = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    vkBeginCommandBuffer(g_cb, &cbi);
    VkImageMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_TRANSFER_READ_BIT,
        .oldLayout = VK_IMAGE_LAYOUT_UNDEFINED, .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = g_img[idx], .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(g_cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    VkClearColorValue black = {{0, 0, 0, 1}}; VkImageSubresourceRange all = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    vkCmdClearColorImage(g_cb, g_img[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &black, 1, &all);
    if (fr) {
        VkMemoryBarrier mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT};
        vkCmdPipelineBarrier(g_cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
        int cw = fr->crop[2] > 0 ? fr->crop[2] : (int)fr->w, ch = fr->crop[3] > 0 ? fr->crop[3] : (int)fr->h;
        double sx = (double)g_ext.width / cw, sy = (double)g_ext.height / ch, s = sx < sy ? sx : sy;
        int dw = (int)(cw * s), dh = (int)(ch * s), dx = ((int)g_ext.width - dw) / 2, dy = ((int)g_ext.height - dh) / 2;
        VkImageBlit bl = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .srcOffsets = {{fr->crop[0], fr->crop[1], 0}, {fr->crop[0] + cw, fr->crop[1] + ch, 1}},
                          .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .dstOffsets = {{dx, dy, 0}, {dx + dw, dy + dh, 1}}};
        if (fr->flip) { bl.srcOffsets[0].y = fr->crop[1] + ch; bl.srcOffsets[1].y = fr->crop[1]; }   // NVN: origem embaixo à esquerda
        const char *f = getenv("DM_FRONT_FILTER");   // nearest para pixel art nítido (padrão); linear com DM_FRONT_FILTER=linear
        vkCmdBlitImage(g_cb, fr->img, VK_IMAGE_LAYOUT_GENERAL, g_img[idx], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl,
                       f && !strcmp(f, "linear") ? VK_FILTER_LINEAR : VK_FILTER_NEAREST);
    }
    b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; b.dstAccessMask = 0; b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; b.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    vkCmdPipelineBarrier(g_cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    vkEndCommandBuffer(g_cb);
    VkPipelineStageFlags ws = VK_PIPELINE_STAGE_TRANSFER_BIT;
    VkSubmitInfo si = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = 1, .pWaitSemaphores = &g_acq, .pWaitDstStageMask = &ws, .commandBufferCount = 1, .pCommandBuffers = &g_cb,
                       .signalSemaphoreCount = 1, .pSignalSemaphores = &g_done};
    struct timespec q0, q1; clock_gettime(CLOCK_MONOTONIC, &q0);
    pthread_mutex_lock(&vkb()->qmu); vkQueueSubmit(g_q, 1, &si, g_fence);
    VkPresentInfoKHR pi = {.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .waitSemaphoreCount = 1, .pWaitSemaphores = &g_done, .swapchainCount = 1, .pSwapchains = &g_sc, .pImageIndices = &idx};
    r = vkQueuePresentKHR(g_q, &pi); pthread_mutex_unlock(&vkb()->qmu);
    clock_gettime(CLOCK_MONOTONIC, &q1); g_qmu_ns += (uint64_t)((q1.tv_sec - q0.tv_sec) * 1000000000ll + (q1.tv_nsec - q0.tv_nsec));
    if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) { static int n; if (n++ < 5) LOG("[RED] [front] vkQueuePresentKHR = %s", vk_result_str(r)); }
    // DM_FRONT_EARLY_UNLOCK=1 (teste): não espera a GPU aqui; o quadro é solto logo e a espera fica para o próximo present (vkWaitForFences no início).
    // A fila é em ordem: o blit lê a textura antes de o jogo desenhar nela de novo. Risco: o replay destruir a textura (troca de tamanho) com o blit pendente.
    static int early = -1; if (early < 0) { const char *e = getenv("DM_FRONT_EARLY_UNLOCK"); early = e && *e == '1'; if (early) LOG("[front] DM_FRONT_EARLY_UNLOCK=1: quadro solto antes do fim do blit"); }
    if (!early) vkWaitForFences(g_dev, 1, &g_fence, 1, UINT64_MAX);   // a textura do jogo fica presa até a GPU terminar de lê-la
}

static uint64_t mono_ns(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (uint64_t)t.tv_sec * 1000000000ull + (uint64_t)t.tv_nsec; }
static void *present_thread(void *p) {
    (void)p; pthread_setname_np(pthread_self(), "front-present");
    if (!vk_up()) { LOG("[RED] [front] sem imagem: o jogo segue sem janela"); return NULL; }
    g_window = 1;
    uint64_t shown = 0, n = 0, t0 = mono_ns(), tl = t0;
    present(NULL);   // tela preta até o primeiro quadro
    while (atomic_load(&g_run)) {
        vkb_frame fr;
        if (!vkb_frame_lock(&fr)) { usleep(4000); continue; }
        if (fr.n == shown) { vkb_frame_unlock(); usleep(2000); continue; }
        int srgb = fr.fmt == VK_FORMAT_R8G8B8A8_SRGB || fr.fmt == VK_FORMAT_B8G8R8A8_SRGB || fr.fmt == VK_FORMAT_A8B8G8R8_SRGB_PACK32;
        if (srgb != g_srgb && g_drmfd >= 0) { g_srgb = srgb; LOG("[front] quadro %s (formato %d): imagem de leitura no mesmo encoding", srgb ? "sRGB" : "UNORM", fr.fmt); }
        if (srgb != g_srgb) {   // a swapchain no mesmo encoding do quadro: o blit decodifica e codifica de novo (gama certa)
            int has = 0; for (uint32_t i = 0; i < g_nf; i++) has |= g_fm[i].format == VK_FORMAT_B8G8R8A8_SRGB || g_fm[i].format == VK_FORMAT_R8G8B8A8_SRGB;
            if (!srgb || has) {
                vkb_frame_unlock();
                pthread_mutex_lock(&vkb()->qmu); vkDeviceWaitIdle(g_dev); pthread_mutex_unlock(&vkb()->qmu);
                g_srgb = srgb; LOG("[front] quadro %s (formato %d): swapchain refeita", srgb ? "sRGB" : "UNORM", fr.fmt);
                if (!swapchain_make()) { LOG("[RED] [front] swapchain não refeita: sem imagem"); return NULL; }
                continue;
            }
        }
        uint64_t p0 = mono_ns();
        // Par do viewport reduzido no shader final: apresentar só a região escrita.
        const char *aw_e = getenv("DM_AW_FINAL_DIV"); int aw_d = aw_e ? atoi(aw_e) : 1;
        if ((aw_d == 2 || aw_d == 4) && fr.w == 1280 && fr.h == 720) {
            fr.crop[0] /= aw_d; fr.crop[1] /= aw_d;
            fr.crop[2] = (fr.crop[2] > 0 ? fr.crop[2] : 1280) / aw_d;
            fr.crop[3] = (fr.crop[3] > 0 ? fr.crop[3] : 720) / aw_d;
        }
        present(&fr); shown = fr.n; vkb_frame_unlock(); n++;
        uint64_t now = mono_ns(); g_lock_ns += now - p0; nper++;
        if (now - tl >= 10000000000ull) {
            LOG("[front] %llu quadros mostrados em %.1f s (%.1f/s), jogo apresentou %llu, quadro %ux%u formato %d; por quadro: quadro preso %.2f ms, qmu preso (submit+present) %.2f ms",
                (unsigned long long)n, (now - t0) / 1e9, n / ((now - t0) / 1e9), (unsigned long long)atomic_load(&g_frames), fr.w, fr.h, fr.fmt,
                nper ? g_lock_ns / 1e6 / nper : 0.0, nper ? g_qmu_ns / 1e6 / nper : 0.0);
            tl = now; g_lock_ns = g_qmu_ns = 0; nper = 0;
        }
    }
    pthread_mutex_lock(&vkb()->qmu); vkDeviceWaitIdle(g_dev); pthread_mutex_unlock(&vkb()->qmu);
    return NULL;
}

// ---------- Controle (evdev) ----------
static int find_pad(char *path, size_t n) {
    const char *e = getenv("DM_EVDEV"); if (e && *e) { snprintf(path, n, "%s", e); return 1; }
    DIR *d = opendir("/dev/input"); if (!d) return 0; struct dirent *de; int found = 0;
    while (!found && (de = readdir(d))) {
        if (strncmp(de->d_name, "event", 5)) continue;
        char p[300], name[128] = ""; snprintf(p, sizeof p, "/dev/input/%s", de->d_name);
        int fd = open(p, O_RDONLY); if (fd < 0) continue;
        ioctl(fd, EVIOCGNAME(sizeof name), name); close(fd);
        if (strstr(name, "joystick") || strstr(name, "gamepad") || strstr(name, "Gamepad")) { snprintf(path, n, "%s", p); found = 1; }
    }
    closedir(d); return found;
}
static uint64_t key_btn(int code) {   // rk3562-joystick, pela posição do Switch (confirmado pelo doster00 no RG43H em 01/12/2026: 305 = direita, 304 = baixo)
    switch (code) {
    case BTN_EAST: return DM_BTN_A;    // 305: direita
    case BTN_SOUTH: return DM_BTN_B;   // 304: baixo
    case BTN_NORTH: return DM_BTN_X;   // 307: cima
    case BTN_WEST: return DM_BTN_Y;    // 308: esquerda
    case BTN_TL: return DM_BTN_L; case BTN_TR: return DM_BTN_R; case BTN_TL2: return DM_BTN_ZL; case BTN_TR2: return DM_BTN_ZR;
    case BTN_SELECT: return DM_BTN_MINUS; case BTN_START: return DM_BTN_PLUS; case BTN_THUMBL: return DM_BTN_LS; case BTN_THUMBR: return DM_BTN_RS;
    case BTN_DPAD_UP: return DM_BTN_UP; case BTN_DPAD_DOWN: return DM_BTN_DOWN; case BTN_DPAD_LEFT: return DM_BTN_LEFT; case BTN_DPAD_RIGHT: return DM_BTN_RIGHT;
    }
    return 0;
}
static void *input_thread(void *p) {
    (void)p; pthread_setname_np(pthread_self(), "front-input");
    char path[300]; if (!find_pad(path, sizeof path)) { LOG("[RED] [front] nenhum controle em /dev/input (DM_EVDEV)"); return NULL; }
    int fd = open(path, O_RDONLY); if (fd < 0) { LOG("[RED] [front] %s: %s", path, strerror(errno)); return NULL; }
    LOG("[front] controle %s", path);
    uint64_t btn = 0; int32_t ax[4] = {0}; int inv = getenv("DM_PAD_INVERT_Y") ? -1 : 1;
    struct input_event ev[32];
    while (atomic_load(&g_run)) {
        ssize_t k = read(fd, ev, sizeof ev); if (k <= 0) { if (errno == EINTR) continue; break; }
        for (size_t i = 0; i < (size_t)k / sizeof *ev; i++) {
            if (ev[i].type == EV_KEY) { uint64_t m = key_btn(ev[i].code); if (ev[i].value) btn |= m; else btn &= ~m; }
            else if (ev[i].type == EV_ABS) {
                int v = ev[i].value; if (v > 32767) v = 32767; if (v < -32767) v = -32767;
                switch (ev[i].code) {   // o Switch tem y para cima positivo; o evdev, para baixo
                case ABS_X: ax[0] = v; break; case ABS_Y: ax[1] = -v * inv; break;
                case ABS_RX: ax[2] = v; break; case ABS_RY: ax[3] = -v * inv; break;
                }
            } else if (ev[i].type == EV_SYN) {
                dm_input_set(btn, ax[0], ax[1], ax[2], ax[3]);
                if ((btn & (DM_BTN_MINUS | DM_BTN_PLUS)) == (DM_BTN_MINUS | DM_BTN_PLUS)) { LOG("[front] Select+Start: saindo"); kill(getpid(), SIGTERM); }
            }
        }
    }
    close(fd); return NULL;
}

// ---------- O guest ----------
void front_run(void (*guest)(void)) {
    pthread_t pt = 0, it = 0;
    if (front_has_window()) pthread_create(&pt, NULL, present_thread, NULL);
    pthread_create(&it, NULL, input_thread, NULL);
    guest();
    const char *d = getenv("DM_NVN_DEMO"); int nvn_demo_run(int frames);
    if (d) { int n = nvn_demo_run(atoi(d) > 0 ? atoi(d) : 3); LOG("[front] demo NVN: %d quadros", n); }
    atomic_store(&g_run, 0);
    if (pt) pthread_join(pt, NULL);
    LOG("[front] fim: o jogo apresentou %llu quadros", (unsigned long long)atomic_load(&g_frames));
}
