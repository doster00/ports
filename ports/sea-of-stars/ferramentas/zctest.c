/* teste do zero-copy no Mali: exportar uma imagem linear como dma-buf. gcc zctest.c -ldl -o zctest */
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <unistd.h>
typedef uint32_t u32; typedef uint64_t u64; typedef int VkResult; typedef void (*fn)(void);
typedef struct { int sType; const void *pNext; u32 flags; const void *app; u32 nl; const char *const *l; u32 ne; const char *const *e; } ici;
typedef struct { int sType; const void *pNext; u32 flags; u32 fam; u32 n; const float *pr; } qci;
typedef struct { int sType; const void *pNext; u32 flags; u32 nq; const qci *q; u32 nl; const char *const *l; u32 ne; const char *const *e; const void *f; } dci;
typedef struct { int sType; const void *pNext; u32 flags; int type; int fmt; u32 w, h, d; u32 mips, layers; int samples, tiling; u32 usage; int share; u32 nqf; const u32 *qf; int layout; } imgci;
typedef struct { u64 size, align; u32 bits; } memreq;
typedef struct { int sType; const void *pNext; u64 size; u32 type; } allocinfo;
typedef struct { int sType; const void *pNext; u32 handles; } extmem;
typedef struct { int sType; const void *pNext; u64 image, buffer; } dedic;
typedef struct { int sType; const void *pNext; u64 mem; u32 handle; } getfd;
typedef struct { u32 flags, heap; } mtype; typedef struct { u64 size; u32 flags; } mheap;
typedef struct { u32 nt; mtype t[32]; u32 nh; mheap h[16]; } mprops;
static fn (*gipa)(void *, const char *);
int main(void)
{
    void *lib = dlopen("libvulkan.so.1", RTLD_NOW); void *inst, *phys[4], *dev; u32 np = 4;
    gipa = (fn (*)(void *, const char *))dlsym(lib, "vkGetInstanceProcAddr");
    VkResult (*CI)(const ici *, const void *, void **) = (void *)gipa(0, "vkCreateInstance");
    ici ii = { 1, 0, 0, 0, 0, 0, 0, 0 };
    printf("instance %d\n", CI(&ii, 0, &inst));
    ((VkResult (*)(void *, u32 *, void **))gipa(inst, "vkEnumeratePhysicalDevices"))(inst, &np, phys);
    static const char *ex[3] = { "VK_KHR_external_memory", "VK_KHR_external_memory_fd", "VK_EXT_external_memory_dma_buf" };
    float pr = 1; qci q = { 2, 0, 0, 0, 1, &pr };
    dci d = { 3, 0, 0, 1, &q, 0, 0, 3, ex, 0 };
    printf("device %d\n", ((VkResult (*)(void *, const dci *, const void *, void **))gipa(inst, "vkCreateDevice"))(phys[0], &d, 0, &dev));
    fn (*gdpa)(void *, const char *) = (void *)gipa(inst, "vkGetDeviceProcAddr");
    VkResult (*CImg)(void *, const imgci *, const void *, u64 *) = (void *)gdpa(dev, "vkCreateImage");
    void (*Req)(void *, u64, memreq *) = (void *)gdpa(dev, "vkGetImageMemoryRequirements");
    VkResult (*Alloc)(void *, const allocinfo *, const void *, u64 *) = (void *)gdpa(dev, "vkAllocateMemory");
    VkResult (*Bind)(void *, u64, u64, u64) = (void *)gdpa(dev, "vkBindImageMemory");
    VkResult (*GetFd)(void *, const getfd *, int *) = (void *)gdpa(dev, "vkGetMemoryFdKHR");
    mprops mp; ((void (*)(void *, mprops *))gipa(inst, "vkGetPhysicalDeviceMemoryProperties"))(phys[0], &mp);
    for (u32 t = 0; t < mp.nt; t++) printf("tipo %u flags 0x%x heap %u\n", t, mp.t[t].flags, mp.t[t].heap);
    printf("GetFd=%p\n", (void *)GetFd);
    u32 handles[2] = { 0x200, 0x1 }; const char *hn[2] = { "dma_buf", "opaque_fd" };
    for (int h = 0; h < 2; h++) for (int ded = 0; ded < 2; ded++) for (int tiling = 1; tiling >= 0; tiling--) {
        extmem emi = { 1000072001, 0, handles[h] };
        imgci ic; memset(&ic, 0, sizeof ic);
        ic.sType = 14; ic.pNext = &emi; ic.type = 1; ic.fmt = 43; ic.w = 1280; ic.h = 720; ic.d = 1; ic.mips = 1; ic.layers = 1;
        ic.samples = 1; ic.tiling = tiling; ic.usage = 0x13;
        u64 img = 0, mem = 0; memreq rq; VkResult r = CImg(dev, &ic, 0, &img);
        if (r) { printf("%s ded=%d tiling=%d: CreateImage %d\n", hn[h], ded, tiling, r); continue; }
        Req(dev, img, &rq);
        for (u32 t = 0; t < mp.nt; t++) {
            if (!(rq.bits & (1u << t))) continue;
            dedic dd = { 1000127001, 0, img, 0 }; extmem ex2 = { 1000072002, ded ? (void *)&dd : 0, handles[h] };
            allocinfo ai = { 5, &ex2, rq.size, t };
            mem = 0; r = Alloc(dev, &ai, 0, &mem);
            if (r) { printf("%s ded=%d tiling=%d tipo %u: Alloc %d\n", hn[h], ded, tiling, t, r); continue; }
            Bind(dev, img, mem, 0);
            getfd gi = { 1000074002, 0, mem, handles[h] }; int fd = -1;
            r = GetFd(dev, &gi, &fd);
            { char lp[64], tg[200] = ""; long n; snprintf(lp, sizeof lp, "/proc/self/fd/%d", fd); n = fd >= 0 ? readlink(lp, tg, sizeof tg - 1) : -1; if (n > 0) tg[n] = 0;
              printf("%s ded=%d tiling=%d tipo %u (flags 0x%x): GetFd %d fd=%d -> %s\n", hn[h], ded, tiling, t, mp.t[t].flags, r, fd, tg); }
            break;
        }
    }
    return 0;
}
