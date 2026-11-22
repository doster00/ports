#pragma once
#include <SDL2/SDL.h>
#include <stdio.h>
#include "platform.h"
#include "so_util.h"

struct hd_config {
    char libhades_so[512] = "lib/libhades.so";  // extracted from the APK by setup.sh
    char apk[512] = "hades.apk";                 // the game reads its assets straight from this zip (nativeStart arg 1)
    char files[512] = "files";                   // saves and settings (arg 2)
    char logfile[512] = "game.log";              // the game's own log (arg 3)
    int swap_ab = 0;        // 1: SDL A/B and X/Y swapped (Nintendo layout)
    int audio_samples = 1024;
    int log_min_prio = 3;   // Android log priority: 3=DEBUG 4=INFO 5=WARN 6=ERROR
    int width = 0, height = 0;  // render size; 0 = the desktop mode
    int refresh = 60;
    float scale = 0;        // nativeStart's UI scale; 0 = the Java app's rule (2..4 by screen height)
};
extern hd_config hd_cfg;

// Our log goes to a copy of the original stderr (made in main): the guest may redirect fd 2 to a
// pipe of its own and drain it through __android_log_*, which must not write back into it.
extern FILE *hd_logf;
#define HD_OUT (hd_logf ? hd_logf : stderr)
#define HD_LOG(fmt, ...) fprintf(HD_OUT, "[hd] " fmt "\n", ##__VA_ARGS__)

SDL_Window *hd_window(void);
void hd_drawable_size(int *w, int *h);
void hd_frame_done(void);
// wsi=fake: a finished frame (host memory, w*h*4 bytes, Vulkan format 44 BGRA or 37 RGBA) to the display;
// called on the game's render thread (main.cpp)
void hd_fake_show(const void *px, uint32_t w, uint32_t h, int32_t format);
extern int hd_fake_display;
void hd_big_report(void);
uintptr_t hd_game_img(void);   // hd_patches.cpp: where the game's Mach-O image is (0 until it is known)
// hd.cfg filemap=<img offsets of malloc call sites>: big blocks from them live in a file on the card
// (libc_extra.cpp), memory the kernel can write out and drop instead of keeping in RAM/zram
void hd_filemap_config(const char *list);   // libc_extra.cpp, HD_BIGALLOC: big heap blocks still held, by caller
extern int hd_vkblock;   // hd.cfg vkblock=N: device memory blocks above N MB refused (vk_fake.inc, with texhalf)
extern int hd_texhalf;   // hd.cfg texhalf=1: ASTC textures at half size (vk_fake.inc)

bool hd_vk_init(void);              // vk_bridge.cpp
bool hd_vk_surface_ok(SDL_Window *win);   // vk_bridge.cpp: can the host Vulkan make a surface for this window?
DynLibFunction *hd_vk_table(void);  // vk_bridge.cpp
void hd_trace_install(DynLibFunction **tables);   // trace.cpp, HD_TRACE=1
bool hd_probe_install(so_module *mod);            // probe.cpp, libhades.so's own log (HD_PROBE=0: off)
