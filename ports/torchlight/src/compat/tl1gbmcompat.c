/*
 * tl1gbmcompat.so - doster00 - compatibilidade GBM/EGL para libmali antiga (R36S, Mali-G31 r13p0 "gbm").
 *
 * A build do Torchlight 1 (ReXGlue + SDL3 estático) foi ligada contra o libgbm do Mesa e pede a API de
 * planos/modificadores (gbm_bo_get_modifier etc.) e o eglGetPlatformDisplay do EGL 1.5. A libmali do R36S
 * só tem a API de um plano e o eglGetPlatformDisplayEXT. Sem isto: "symbol lookup error: gbm_bo_get_modifier".
 *
 * Semântica: buffer de plano único, sem modificador (DRM_FORMAT_MOD_INVALID => SDL não pede DRM_MODE_FB_MODIFIERS),
 * stride/handle do plano 0 = API antiga, offset 0. Carregar com LD_PRELOAD só quando faltar no sistema.
 */
#include <stdint.h>
#include <stddef.h>
#include <dlfcn.h>

struct gbm_bo;
union gbm_bo_handle { void *ptr; int32_t s32; uint32_t u32; int64_t s64; uint64_t u64; };

extern union gbm_bo_handle gbm_bo_get_handle(struct gbm_bo *bo);
extern uint32_t gbm_bo_get_stride(struct gbm_bo *bo);

#define TL1_DRM_FORMAT_MOD_INVALID 0x00ffffffffffffffULL

uint64_t gbm_bo_get_modifier(struct gbm_bo *bo) { (void)bo; return TL1_DRM_FORMAT_MOD_INVALID; }
int gbm_bo_get_plane_count(struct gbm_bo *bo) { (void)bo; return 1; }

union gbm_bo_handle gbm_bo_get_handle_for_plane(struct gbm_bo *bo, int plane) {
    if (plane == 0) return gbm_bo_get_handle(bo);
    union gbm_bo_handle h; h.u64 = 0; h.s32 = -1; return h;
}
uint32_t gbm_bo_get_stride_for_plane(struct gbm_bo *bo, int plane) { return plane == 0 ? gbm_bo_get_stride(bo) : 0; }
uint32_t gbm_bo_get_offset(struct gbm_bo *bo, int plane) { (void)bo; (void)plane; return 0; }

/* ---- EGL 1.5 eglGetPlatformDisplay -> EGL_EXT_platform_base ---- */
typedef void *EGLDisplay;
typedef intptr_t EGLAttrib;
typedef int32_t EGLint;
typedef unsigned int EGLenum;
#define TL1_EGL_NONE 0x3038

extern void *eglGetProcAddress(const char *name);
extern EGLDisplay eglGetDisplay(void *native_display);

EGLDisplay eglGetPlatformDisplay(EGLenum platform, void *native_display, const EGLAttrib *attrib_list) {
    typedef EGLDisplay (*ext_fn)(EGLenum, void *, const EGLint *);
    ext_fn ext = (ext_fn)eglGetProcAddress("eglGetPlatformDisplayEXT");
    if (ext) {
        EGLint conv[64]; int n = 0;
        if (attrib_list) {
            while (attrib_list[n] != TL1_EGL_NONE && n < 62) { conv[n] = (EGLint)attrib_list[n]; n++; }
        }
        conv[n] = TL1_EGL_NONE;
        EGLDisplay d = ext(platform, native_display, attrib_list ? conv : NULL);
        if (d) return d;
    }
    return eglGetDisplay(native_display);
}
