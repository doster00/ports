#pragma once
#include <SDL2/SDL.h>
#include <stdio.h>

struct wd_config {
    char loader_so[512] = "lib/libwelldweller_loader.so";
    char game_so[512] = "lib/libwelldweller_game.so";
    char romfs[512] = "romfs";
    char save[512] = "saves";
    char start_order[32] = "game,romfs,save";  // order of nativeStart's three strings (the loader logs it)
    int swap_ab = 0;        // 1: SDL A (bottom) -> Switch A instead of the positional mapping
    int audio_samples = 1024;
    int log_min_prio = 3;   // Android log priority: 3=DEBUG 4=INFO 5=WARN 6=ERROR
    int gles_major = 3, gles_minor = 2;
    int vsync = 1;
    int width = 0, height = 0;  // render size; 0 = the desktop mode. Smaller = less GPU work, scaled by SDL/RGA
};
extern wd_config wd_cfg;

// Our log goes to a copy of the original stderr (made in main): the guest redirects fd 2 to a
// pipe of its own and drains it through __android_log_print, which must not write back into it.
extern FILE *wd_logf;
#define WD_OUT (wd_logf ? wd_logf : stderr)
#define WD_LOG(fmt, ...) fprintf(WD_OUT, "[wd] " fmt "\n", ##__VA_ARGS__)

SDL_Window *wd_window(void);
SDL_GLContext wd_glcontext(void);
void wd_drawable_size(int *w, int *h);
void wd_frame_done(void);
void wd_egl_capture(void);
