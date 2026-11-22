// hdloader: runs the Android build of Hades (com.hades.port) on aarch64 Linux.
// libhades.so (Android ELF) loads the game's iOS executable itself (Mach-O, assets/Game.iOS.Netflix.arm64),
// with its own Objective-C runtime and a small "Metal" over Vulkan. Here gmloader-next's ELF loader and
// bionic->glibc bridges load that library, this program plays the part of MainActivity and Pads
// (docs/dex-classes.txt, docs/exports.txt) and feeds it SDL2's window, audio and controller; the Vulkan
// calls go to the host's driver through vk_bridge.cpp.
#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/stat.h>
#include <limits.h>
#include <math.h>
#include <string>
#include <map>
#include <mutex>
#include <thread>
#include <condition_variable>
#include <vector>
#include <dirent.h>
#include <sched.h>
#include <pthread.h>

#include "platform.h"
#include "so_util.h"
#include "io_util.h"
#include "jni.h"
#include "jni_internals.h"
#include "compat/gmloader/configuration.h"
#include "hd.h"

// ---- what gmloader-next's shared code expects the program to define
gml_config gmloader_config;
__attribute__((weak)) int setup_ended = 0;
__attribute__((weak)) double FORCE_PLATFORM = 0;
__attribute__((weak)) const char *gc_workdir = nullptr;
__attribute__((weak)) int relaunch_flag = 0;
__attribute__((weak)) char *program_name = nullptr;
thread_local int tls0[2 << 12] = {};   // see gmloader-next main.cpp: keeps the guest's TLS use from smashing the stack

extern DynLibFunction symtable_libc[];
extern DynLibFunction symtable_zlib[];
extern DynLibFunction symtable_android[];  // android_shims.cpp
extern DynLibFunction symtable_hd_libc[];  // libc_extra.cpp: libc calls gmloader-next's table lacks
extern DynLibFunction symtable_hd_libm[];  // libm_table.cpp: the host's libm (same ABI)

DynLibFunction *so_static_patches[32] = { NULL };
DynLibFunction *so_dynamic_libraries[32] = { NULL };
so_module *hd_loader_mod = nullptr;
const char *hd_loader_path = nullptr;

hd_config hd_cfg;
FILE *hd_logf = nullptr;
static SDL_Window *g_win;
static int g_frames;  // written by the game's render thread, read by the main loop
SDL_Window *hd_window(void) { return g_win; }
extern int hd_fake_wsi;   // vk_bridge.cpp (vk_fake.inc): hd.cfg wsi=fake
void hd_drawable_size(int *w, int *h)
{
    if (hd_fake_wsi) {   // the game draws at hd.cfg width x height; hd_fake_show scales it to the screen
        if (hd_cfg.width > 0 && hd_cfg.height > 0) { *w = hd_cfg.width; *h = hd_cfg.height; }
        else SDL_GetWindowSize(g_win, w, h);
    } else SDL_Vulkan_GetDrawableSize(g_win, w, h);
}

// wsi=fake: the frame comes as host memory and goes to the screen through an SDL renderer (GLES on the
// kmsdrm console) owned by a display thread of its own: the game's render thread only hands the buffer
// over (and waits, at most, for the previous frame's upload), never for the page flip.
static SDL_Renderer *g_ren;
static SDL_Texture *g_tex;
static uint32_t g_tex_w, g_tex_h; static int32_t g_tex_fmt;
static std::mutex g_dmu;
static std::condition_variable g_dcv;
static const void *g_dpx; static uint32_t g_dw, g_dh; static int32_t g_dfmt; static bool g_dfull;
static void show_now(const void *px, uint32_t w, uint32_t h, int32_t format, bool release);

// hd.cfg showfps=1: frames shown per second, top left, in 3x5 block digits (no font needed)
static int g_showfps;
static void draw_fps(void)
{
    static const uint16_t dig[10] = { 0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF };
    static Uint32 t0; static int n, shown;
    Uint32 now = SDL_GetTicks();
    if (!t0) t0 = now;
    n++;
    if (now - t0 >= 1000) { shown = (int)(n * 1000.0 / (now - t0) + 0.5); n = 0; t0 = now; }
    char s[8]; snprintf(s, sizeof s, "%d", shown);
    const int px = 3, x0 = 6, y0 = 6;
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    SDL_Rect bg = { x0 - 3, y0 - 3, (int)strlen(s) * 4 * px + 3, 5 * px + 6 };
    SDL_RenderFillRect(g_ren, &bg);
    SDL_SetRenderDrawColor(g_ren, 255, 255, 0, 255);
    for (int i = 0; s[i]; i++) {
        uint16_t g = dig[s[i] - '0'];
        for (int r = 0; r < 5; r++)
            for (int c = 0; c < 3; c++)
                if (g >> (14 - (r * 3 + c)) & 1) { SDL_Rect q = { x0 + (i * 4 + c) * px, y0 + r * px, px, px }; SDL_RenderFillRect(g_ren, &q); }
    }
}
static void display_loop()
{
    pthread_setname_np(pthread_self(), "hdDisplay");
    for (;;) {
        const void *px; uint32_t w, h; int32_t f;
        {
            std::unique_lock<std::mutex> lk(g_dmu);
            g_dcv.wait(lk, [] { return g_dfull; });
            px = g_dpx; w = g_dw; h = g_dh; f = g_dfmt;
        }
        show_now(px, w, h, f, true);
    }
}
static void display_release()   // the frame is in the texture: its buffer may be used again
{
    { std::lock_guard<std::mutex> lk(g_dmu); g_dfull = false; }
    g_dcv.notify_all();
}
void hd_fake_show(const void *px, uint32_t w, uint32_t h, int32_t format)
{
    static bool started;
    if (!started) { started = true; std::thread(display_loop).detach(); }
    std::unique_lock<std::mutex> lk(g_dmu);
    g_dcv.wait(lk, [] { return !g_dfull; });
    g_dpx = px; g_dw = w; g_dh = h; g_dfmt = format; g_dfull = true;
    lk.unlock();
    g_dcv.notify_all();
}
static void show_now(const void *px, uint32_t w, uint32_t h, int32_t format, bool release)
{
    static bool failed;
    if (failed) { if (release) display_release(); return; }
    if (!g_ren) {
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
        g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_ACCELERATED);
        if (!g_ren) { HD_LOG("fake display: SDL_CreateRenderer: %s", SDL_GetError()); failed = true; if (release) display_release(); return; }
        SDL_RendererInfo ri; SDL_GetRendererInfo(g_ren, &ri);
        int ow, oh; SDL_GetRendererOutputSize(g_ren, &ow, &oh);
        HD_LOG("fake display: renderer %s, output %dx%d", ri.name, ow, oh);
    }
    if (!g_tex || g_tex_w != w || g_tex_h != h || g_tex_fmt != format) {
        if (g_tex) SDL_DestroyTexture(g_tex);
        Uint32 f = format == 37 ? SDL_PIXELFORMAT_ABGR8888 : SDL_PIXELFORMAT_ARGB8888;   // RGBA / BGRA bytes
        g_tex = SDL_CreateTexture(g_ren, f, SDL_TEXTUREACCESS_STREAMING, (int)w, (int)h);
        if (!g_tex) { HD_LOG("fake display: SDL_CreateTexture: %s", SDL_GetError()); failed = true; if (release) display_release(); return; }
        SDL_SetTextureBlendMode(g_tex, SDL_BLENDMODE_NONE);
        g_tex_w = w; g_tex_h = h; g_tex_fmt = format;
        HD_LOG("fake display: frames %ux%u, format %d", w, h, format);
    }
    SDL_UpdateTexture(g_tex, NULL, px, (int)w * 4);
    // HD_SHOT=N: every N frames the frame goes to /tmp/hdshot.raw (w*h*4 bytes, as the format says), as a
    // screen capture for devices where kmsgrab does not work
    // Also on demand: `touch /tmp/hdshot.now` saves the next frame (checked every 30 frames).
    static int shot_every = getenv("HD_SHOT") ? atoi(getenv("HD_SHOT")) : 0, shot_n, poll_n;
    bool asked = ++poll_n % 30 == 0 && access("/tmp/hdshot.now", F_OK) == 0;
    if (asked) unlink("/tmp/hdshot.now");
    if (asked || (shot_every > 0 && ++shot_n % shot_every == 0)) {
        if (FILE *f = fopen("/tmp/hdshot.raw.part", "wb")) {
            fwrite(px, 4, (size_t)w * h, f); fclose(f);
            rename("/tmp/hdshot.raw.part", "/tmp/hdshot.raw");
            HD_LOG("shot: frame %d, %ux%u format %d", shot_n, w, h, format);
        }
    }
    if (release) display_release();
    int ow, oh; SDL_GetRendererOutputSize(g_ren, &ow, &oh);
    // keep the frame's aspect, centered
    SDL_Rect d;
    if ((int64_t)ow * h > (int64_t)oh * w) { d.h = oh; d.w = (int)((int64_t)oh * w / h); }
    else { d.w = ow; d.h = (int)((int64_t)ow * h / w); }
    d.x = (ow - d.w) / 2; d.y = (oh - d.h) / 2;
    if (d.w != ow || d.h != oh) { SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255); SDL_RenderClear(g_ren); }
    SDL_RenderCopy(g_ren, g_tex, NULL, &d);
    if (g_showfps) draw_fps();
    SDL_RenderPresent(g_ren);
}
void hd_frame_done(void) { __atomic_fetch_add(&g_frames, 1, __ATOMIC_RELAXED); }

// hd.cfg pin=1 (4 cores: R36S): the game's two busy threads get a core each - the busiest MainThread
// core 1, RenderThread core 2 - and every other thread (FMOD mixer, frame tasks, the Mali driver's,
// hdDisplay...) shares cores 0 and 3. Run every few seconds: new threads inherit their creator's core.
static int g_pin;
static void pin_threads(void)
{
    static std::map<int, unsigned long> last_ticks;
    static std::map<int, int> placed;   // tid -> mask set
    struct T { int tid; std::string name; unsigned long ticks; };
    std::vector<T> ts;
    char path[64];
    if (DIR *d = opendir("/proc/self/task")) {
        while (struct dirent *e = readdir(d)) {
            int tid = atoi(e->d_name); if (tid <= 0) continue;
            T t = { tid, "", 0 };
            snprintf(path, sizeof path, "/proc/self/task/%d/comm", tid);
            if (FILE *f = fopen(path, "r")) { char n[32] = ""; if (fgets(n, sizeof n, f)) t.name = n; fclose(f); }
            while (!t.name.empty() && (t.name.back() == '\n')) t.name.pop_back();
            snprintf(path, sizeof path, "/proc/self/task/%d/stat", tid);
            if (FILE *f = fopen(path, "r")) {
                char buf[512]; size_t n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0; fclose(f);
                char *p = strrchr(buf, ')'); unsigned long ut = 0, st = 0;
                if (p) sscanf(p + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu", &ut, &st);
                t.ticks = ut + st;
            }
            ts.push_back(t);
        }
        closedir(d);
    }
    // the busiest thread of each name gets the core (there are two MainThreads and two RenderThreads)
    int main_tid = 0, rend_tid = 0; unsigned long best = 0, bestr = 0;
    for (auto &t : ts) {
        unsigned long dt = t.ticks - (last_ticks.count(t.tid) ? last_ticks[t.tid] : 0);
        if (t.name == "MainThread" && dt >= best) { best = dt; main_tid = t.tid; }
        if (t.name == "RenderThread" && dt >= bestr) { bestr = dt; rend_tid = t.tid; }
    }
    for (auto &t : ts) {
        last_ticks[t.tid] = t.ticks;
        int mask = t.tid == main_tid ? 0x2 : t.tid == rend_tid ? 0x4 : 0x9;
        if (placed.count(t.tid) && placed[t.tid] == mask) continue;
        cpu_set_t cs; CPU_ZERO(&cs);
        for (int c = 0; c < 4; c++) if (mask >> c & 1) CPU_SET(c, &cs);
        if (sched_setaffinity(t.tid, sizeof cs, &cs) == 0) {
            placed[t.tid] = mask;
            if (mask != 0x9) HD_LOG("pin: %s (%d) -> core %d", t.name.c_str(), t.tid, mask == 0x2 ? 1 : 2);
        }
    }
}

// ---- MainActivity's and Pads' native methods, all static (descriptors in docs/dex-classes.txt)
typedef jboolean (*fn_Clean)(JNIEnv *, jclass);
typedef jboolean (*fn_Start)(JNIEnv *, jclass, jstring, jstring, jstring, jstring, jint, jint, jfloat, jint);
typedef void     (*fn_Surface)(JNIEnv *, jclass, jobject);
typedef void     (*fn_Lifecycle)(JNIEnv *, jclass, jboolean);
typedef void     (*fn_PadName)(JNIEnv *, jclass, jint, jstring, jint);
typedef void     (*fn_PadState)(JNIEnv *, jclass, jint, jboolean, jint, jfloatArray);
// natives registered with RegisterNatives (see the patch in third_party/gmloader-next/jni/jni.cpp)
static std::map<std::string, void *> g_registered;
extern "C" void hd_on_register_natives(const JNINativeMethod *m, jint n)
{
    for (jint i = 0; i < n; i++) {
        g_registered[m[i].name] = m[i].fnPtr;
        HD_LOG("RegisterNatives: %s %s -> %p", m[i].name, m[i].signature, m[i].fnPtr);
    }
}
// JNI_OnLoad does FindClass("com/hades/port/MainActivity") before RegisterNatives, and the game
// looks up Haptics too: gmloader-next's FindClass answers NULL for a class it does not know
// ("lifecycle: RegisterNatives failed"), so both exist here as classes with no methods or fields.
static const ManagedMethod no_methods[] = {{}};
static const FieldId no_fields[] = {{}};
static Class cls_main = {"com/hades/port/MainActivity", "MainActivity", no_methods, NULL, no_fields, 0};
static Class cls_haptics = {"com/hades/port/Haptics", "Haptics", no_methods, NULL, no_fields, 0};
static Class cls_pads = {"com/hades/port/Pads", "Pads", no_methods, NULL, no_fields, 0};
#define MAIN_NAME(n) "Java_com_hades_port_MainActivity_" #n
#define PADS_NAME(n) "Java_com_hades_port_Pads_" #n

static float g_deadzone = 0.15f;   // hd.cfg deadzone=
static int g_flip_y = 1;           // hd.cfg flip_y=

static void load_config(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) { HD_LOG("no %s, using defaults", path); return; }
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (line[0] == '#' || !eq) continue;
        *eq = 0;
        char *k = line, *v = eq + 1;
        v[strcspn(v, "\r\n")] = 0;
#define S(name) if (!strcmp(k, #name)) { snprintf(hd_cfg.name, sizeof hd_cfg.name, "%s", v); continue; }
#define I(name) if (!strcmp(k, #name)) { hd_cfg.name = atoi(v); continue; }
        S(libhades_so) S(apk) S(files) S(logfile)
        I(swap_ab) I(audio_samples) I(log_min_prio) I(width) I(height) I(refresh)
        if (!strcmp(k, "scale")) { hd_cfg.scale = (float)atof(v); continue; }
        if (!strcmp(k, "deadzone")) { g_deadzone = fminf(0.9f, fmaxf(0.0f, (float)atof(v))); continue; }
        if (!strcmp(k, "flip_y")) { g_flip_y = atoi(v); continue; }
        if (!strcmp(k, "wsi")) { hd_fake_wsi = !strcmp(v, "fake"); continue; }
        if (!strcmp(k, "show")) { hd_fake_display = atoi(v); continue; }
        if (!strcmp(k, "texhalf")) { hd_texhalf = atoi(v); continue; }
        if (!strcmp(k, "vkblock")) { hd_vkblock = atoi(v); continue; }
        if (!strcmp(k, "filemap")) { hd_filemap_config(v); continue; }
        if (!strcmp(k, "pin")) { g_pin = atoi(v); continue; }
        if (!strcmp(k, "showfps")) { g_showfps = atoi(v); continue; }
        HD_LOG("unknown key '%s' in %s", k, path);
    }
    fclose(f);
}

static std::string absolute(const char *p)
{
    if (p[0] == '/') return p;
    char cwd[PATH_MAX]; if (!getcwd(cwd, sizeof cwd)) return p;
    return std::string(cwd) + "/" + p;
}

// Pads.java: nativePadState(slot, connected, buttons, float[8] axes). Button bit = Pads.BTN_*,
// axes = LX, LY, RX, RY, hat X, hat Y, L2, R2 (sticks -1..1, down positive; triggers 0..1).
enum { B_A = 0, B_B, B_X, B_Y, B_L1, B_R1, B_MENU, B_OPTIONS, B_L3, B_R3, B_UP, B_DOWN, B_LEFT, B_RIGHT, B_HOME };

// analog sticks: raw SDL values (-1..1, down positive) and their processing (hd.cfg: deadzone, flip_y)
static float g_raw[4];
static void stick_out(int i, float *axes)   // i = 0 left stick, 2 right stick
{
    float x = g_raw[i], y = g_flip_y ? -g_raw[i + 1] : g_raw[i + 1];
    float m = hypotf(x, y), dz = g_deadzone;
    if (m <= dz || m <= 0) { axes[i] = axes[i + 1] = 0; return; }
    float k = (fminf(m, 1.0f) - dz) / (1.0f - dz) / m;
    axes[i] = x * k; axes[i + 1] = y * k;
}

static int pad_bit(int sdl_button)
{
    switch (sdl_button) {
    case SDL_CONTROLLER_BUTTON_A: return hd_cfg.swap_ab ? B_B : B_A;
    case SDL_CONTROLLER_BUTTON_B: return hd_cfg.swap_ab ? B_A : B_B;
    case SDL_CONTROLLER_BUTTON_X: return hd_cfg.swap_ab ? B_Y : B_X;
    case SDL_CONTROLLER_BUTTON_Y: return hd_cfg.swap_ab ? B_X : B_Y;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return B_L1;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return B_R1;
    case SDL_CONTROLLER_BUTTON_BACK: return B_MENU;
    case SDL_CONTROLLER_BUTTON_START: return B_OPTIONS;
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return B_L3;
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return B_R3;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return B_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return B_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return B_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return B_RIGHT;
    case SDL_CONTROLLER_BUTTON_GUIDE: return B_HOME;
    }
    return -1;
}

int main(int argc, char **argv)
{
    program_name = argv[0];
    // keep the real stderr for our log before the guest gets a chance to redirect fd 2
    int logfd = dup(2);
    if (logfd >= 0 && (hd_logf = fdopen(logfd, "w"))) setvbuf(hd_logf, NULL, _IONBF, 0);
    const char *cfg = "hd.cfg";
    for (int i = 1; i < argc - 1; i++) if (!strcmp(argv[i], "-c")) cfg = argv[i + 1];
    load_config(cfg);
    mkdir(hd_cfg.files, 0755);

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_HAPTIC) != 0) {
        HD_LOG("SDL_Init: %s", SDL_GetError()); return 1;
    }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_DisplayMode dm = {};
    if (SDL_GetDesktopDisplayMode(0, &dm) != 0) { dm.w = 1280; dm.h = 720; }
    SDL_DisplayMode want = dm;
    {
        int n = SDL_GetNumDisplayModes(0);
        char list[512] = ""; size_t used = 0;
        for (int i = 0; i < n && used < sizeof list - 16; i++) {
            SDL_DisplayMode m; SDL_GetDisplayMode(0, i, &m);
            used += snprintf(list + used, sizeof list - used, "%dx%d@%d ", m.w, m.h, m.refresh_rate);
        }
        HD_LOG("display modes: %s(desktop %dx%d)", list, dm.w, dm.h);
        if (hd_cfg.width > 0 && hd_cfg.height > 0 && hd_fake_wsi)
            HD_LOG("render size %dx%d, scaled to the screen", hd_cfg.width, hd_cfg.height);   // display mode untouched
        else if (hd_cfg.width > 0 && hd_cfg.height > 0) {
            SDL_DisplayMode ask = dm; ask.w = hd_cfg.width; ask.h = hd_cfg.height;
            if (SDL_GetClosestDisplayMode(0, &ask, &want)) HD_LOG("render mode %dx%d (asked %dx%d)", want.w, want.h, hd_cfg.width, hd_cfg.height);
            else { HD_LOG("no mode close to %dx%d, using the desktop one", hd_cfg.width, hd_cfg.height); want = dm; }
        }
    }
    g_win = SDL_CreateWindow("Hades", 0, 0, want.w, want.h, (hd_fake_wsi ? (hd_fake_display ? SDL_WINDOW_OPENGL : 0) : SDL_WINDOW_VULKAN) | SDL_WINDOW_FULLSCREEN);
    if (!g_win) { HD_LOG("SDL_CreateWindow: %s", SDL_GetError()); return 1; }
    if (want.w != dm.w || want.h != dm.h) SDL_SetWindowDisplayMode(g_win, &want);
    if (!hd_fake_wsi && !hd_vk_surface_ok(g_win)) {
        // this system's Vulkan has no surface for the window (other dArkOS builds on the RG52 Mini): the
        // frames go through the loader instead (wsi=fake), drawn at the asked size and scaled by SDL/GLES
        HD_LOG("no Vulkan surface here: the frames go through the loader (wsi=fake)");
        SDL_DestroyWindow(g_win);
        hd_fake_wsi = 1;
        g_win = SDL_CreateWindow("Hades", 0, 0, dm.w, dm.h, (hd_fake_display ? SDL_WINDOW_OPENGL : 0) | SDL_WINDOW_FULLSCREEN);
        if (!g_win) { HD_LOG("SDL_CreateWindow: %s", SDL_GetError()); return 1; }
    }
    int dw, dh; hd_drawable_size(&dw, &dh);
    HD_LOG("window %dx%d", dw, dh);
    if (!hd_vk_init()) return 1;

    so_dynamic_libraries[0] = hd_vk_table();
    so_dynamic_libraries[1] = symtable_android;
    so_dynamic_libraries[2] = symtable_hd_libc;
    so_dynamic_libraries[3] = symtable_libc;
    so_dynamic_libraries[4] = symtable_hd_libm;
    so_dynamic_libraries[5] = symtable_zlib;
    so_dynamic_libraries[6] = NULL;
    if (getenv("HD_TRACE")) hd_trace_install(so_dynamic_libraries);

    ClassRegistry::register_class(cls_main);
    ClassRegistry::register_class(cls_haptics);
    ClassRegistry::register_class(cls_pads);
    JavaVM *vm = NULL; JNIEnv *env = NULL;
    if (JNI_CreateJavaVM(&vm, &env, NULL) != JNI_OK) { HD_LOG("fake JNI init failed"); return 1; }

    void *buf = NULL; size_t sz = 0;
    if (!io_load_file(hd_cfg.libhades_so, &buf, &sz)) { HD_LOG("cannot read %s (run setup.sh first)", hd_cfg.libhades_so); return 1; }
    static so_module loader = {};
    static std::string loader_abs = absolute(hd_cfg.libhades_so);
    hd_loader_path = loader_abs.c_str();
    hd_loader_mod = &loader;   // dladdr answers for it (libc_extra.cpp); set before so_load runs its init_array
    if (so_load(&loader, hd_cfg.libhades_so, 0, buf, sz) != 0) { HD_LOG("so_load(%s) failed", hd_cfg.libhades_so); return 1; }
    HD_LOG("%s loaded", hd_cfg.libhades_so);
    hd_probe_install(&loader);
    auto JNI_OnLoad = (jint (*)(JavaVM *, void *))so_symbol(&loader, "JNI_OnLoad");
    if (JNI_OnLoad) { jint v = JNI_OnLoad(vm, NULL); HD_LOG("JNI_OnLoad -> 0x%x", v); }

    auto clean     = (fn_Clean)so_symbol(&loader, MAIN_NAME(nativeClean));
    auto start     = (fn_Start)so_symbol(&loader, MAIN_NAME(nativeStart));
    auto surfaceFn = (fn_Surface)so_symbol(&loader, MAIN_NAME(nativeSurface));
    auto lifecycle = (fn_Lifecycle)so_symbol(&loader, MAIN_NAME(nativeLifecycle));
    if (!lifecycle && g_registered.count("nativeLifecycle")) lifecycle = (fn_Lifecycle)g_registered["nativeLifecycle"];
    HD_LOG("nativeLifecycle: %p, %zu natives registered", (void *)lifecycle, g_registered.size());
    // libhades.so writes its Vulkan pipeline cache (files/Library/Caches/hades-vk-pipelines.bin) only when
    // the app goes to the background; quitting used to _exit before that, so every launch compiled the
    // ~2000 pipelines again. It takes no arguments and only calls vkGetPipelineCacheData (thread-safe).
    auto save_cache = (void (*)(void))so_symbol(&loader, "vk_save_pipeline_cache");
    auto padName   = (fn_PadName)so_symbol(&loader, PADS_NAME(nativePadName));
    auto padState  = (fn_PadState)so_symbol(&loader, PADS_NAME(nativePadState));
    if (!start || !surfaceFn) { HD_LOG("libhades.so is missing nativeStart/nativeSurface"); return 1; }

    // MainActivity.onCreate: screen size as [long side, short side], the UI scale (2..4 by height),
    // devBundle "" (the bundle ships inside the APK) and the APK path as the data source.
    int w = dw > dh ? dw : dh, h = dw > dh ? dh : dw;
    float scale = hd_cfg.scale > 0 ? hd_cfg.scale : fminf(4.0f, fmaxf(2.0f, roundf(h / 414.0f)));
    std::string apk = absolute(hd_cfg.apk), files = absolute(hd_cfg.files), logf_ = absolute(hd_cfg.logfile);
    if (hd_fake_wsi) {
        // R36S (Mali-G31 blob): with the pipeline cache of an earlier run the game never makes its swapchain
        // (stuck before the first frame, every time); without it, it starts. Cause not found yet.
        std::string pc = files + "/Library/Caches/hades-vk-pipelines.bin";
        if (unlink(pc.c_str()) == 0) HD_LOG("wsi=fake: pipeline cache of the last run removed (it stalls the start here)");
    }
    if (clean) HD_LOG("nativeClean -> %d", clean(env, NULL));
    HD_LOG("nativeStart(\"%s\", \"%s\", \"%s\", \"\", %d, %d, %.1f, %d)", apk.c_str(), files.c_str(), logf_.c_str(), w, h, scale, hd_cfg.refresh);
    jboolean ok = start(env, NULL, env->NewStringUTF(apk.c_str()), env->NewStringUTF(files.c_str()),
                        env->NewStringUTF(logf_.c_str()), env->NewStringUTF(""), w, h, scale, hd_cfg.refresh);
    HD_LOG("nativeStart returned %d", ok);
    if (!ok) return 2;

    // surfaceCreated: a Surface object for ANativeWindow_fromSurface (the bridge ignores what it is)
    jobject surface = env->NewStringUTF("android/view/Surface");
    surfaceFn(env, NULL, surface);
    if (lifecycle) lifecycle(env, NULL, JNI_FALSE);   // onResume

    SDL_GameController *pad = NULL;
    for (int i = 0; i < SDL_NumJoysticks() && !pad; i++)
        if (SDL_IsGameController(i)) pad = SDL_GameControllerOpen(i);
    HD_LOG("controller: %s", pad ? SDL_GameControllerName(pad) : "none");

    jint buttons = 0; float axes[8] = {};
    auto push = [&]() {
        if (!padState) return;
        jfloatArray arr = env->NewFloatArray(8);
        env->SetFloatArrayRegion(arr, 0, 8, axes);
        padState(env, NULL, 0, JNI_TRUE, buttons, arr);
    };
    if (pad && padName) padName(env, NULL, 0, env->NewStringUTF(SDL_GameControllerName(pad)), 0);
    if (pad) push();

    bool select_down = false, quit = false;
    Uint32 last_report = SDL_GetTicks();
    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT: quit = true; break;
            case SDL_CONTROLLERDEVICEADDED:
                if (!pad) {
                    pad = SDL_GameControllerOpen(e.cdevice.which);
                    if (pad && padName) padName(env, NULL, 0, env->NewStringUTF(SDL_GameControllerName(pad)), 0);
                    if (pad) push();
                }
                break;
            case SDL_CONTROLLERBUTTONDOWN:
            case SDL_CONTROLLERBUTTONUP: {
                bool down = e.type == SDL_CONTROLLERBUTTONDOWN;
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_BACK) select_down = down;
                if (down && select_down && e.cbutton.button == SDL_CONTROLLER_BUTTON_START) { quit = true; break; }  // Select+Start: exit
                int bit = pad_bit(e.cbutton.button);
                if (bit >= 0) {
                    if (down) buttons |= 1 << bit; else buttons &= ~(1 << bit);
                    // Pads.hatFromButtons: the d-pad also goes into the hat axes (X = right - left,
                    // Y = up - down). libhades.so reads those first; its fallback on the button bits turns
                    // -1 into 4294967295 (unsigned convert), so down/left read as up/right without them.
                    axes[4] = (float)(((buttons >> B_RIGHT) & 1) - ((buttons >> B_LEFT) & 1));
                    axes[5] = (float)(((buttons >> B_UP) & 1) - ((buttons >> B_DOWN) & 1));
                    push();
                }
                break;
            }
            case SDL_CONTROLLERAXISMOTION: {
                // Same treatment as Pads.stick() in the APK: Y is negated (the game wants up positive,
                // SDL gives down positive) and a radial dead zone is cut out, the rest rescaled to 0..1.
                float v = e.caxis.value / 32767.0f;
                if (v < -1) v = -1;
                float old[8]; memcpy(old, axes, sizeof old);
                switch (e.caxis.axis) {
                case SDL_CONTROLLER_AXIS_LEFTX: g_raw[0] = v; stick_out(0, axes); break;
                case SDL_CONTROLLER_AXIS_LEFTY: g_raw[1] = v; stick_out(0, axes); break;
                case SDL_CONTROLLER_AXIS_RIGHTX: g_raw[2] = v; stick_out(2, axes); break;
                case SDL_CONTROLLER_AXIS_RIGHTY: g_raw[3] = v; stick_out(2, axes); break;
                case SDL_CONTROLLER_AXIS_TRIGGERLEFT: axes[6] = v < 0.05f ? 0 : v; break;
                case SDL_CONTROLLER_AXIS_TRIGGERRIGHT: axes[7] = v < 0.05f ? 0 : v; break;
                }
                if (memcmp(old, axes, sizeof old)) push();
                break;
            }
            }
        }
        // HD_KICK=<ms>: once the guest's run loop is up, send it a pause+resume so that UIKit's
        // applicationDidBecomeActive path runs (lifecycle_pump only acts on a background->foreground edge).
        static int kick_ms = getenv("HD_KICK") ? atoi(getenv("HD_KICK")) : 0;
        static Uint32 t0 = SDL_GetTicks();
        static int kick_stage = 0;
        if (kick_ms > 0 && lifecycle) {
            Uint32 el = SDL_GetTicks() - t0;
            if (kick_stage == 0 && el >= (Uint32)kick_ms) { HD_LOG("kick: pause"); lifecycle(env, NULL, JNI_TRUE); kick_stage = 1; }
            else if (kick_stage == 1 && el >= (Uint32)kick_ms + 1000) { HD_LOG("kick: resume"); lifecycle(env, NULL, JNI_FALSE); kick_stage = 2; }
        }
        // save the pipeline cache now and then (1, 2.5 and 5 min, then every 5 min), so a forced close
        // (START+L3) keeps the pipelines compiled so far
        static Uint32 next_save = SDL_GetTicks() + 60000, saves = 0;
        if (save_cache && SDL_GetTicks() >= next_save) {
            save_cache();
            saves++;
            next_save = SDL_GetTicks() + (saves == 1 ? 90000 : saves == 2 ? 150000 : 300000);
        }
        static Uint32 next_pin;
        if (g_pin && SDL_GetTicks() >= next_pin) { next_pin = SDL_GetTicks() + 3000; pin_threads(); }
        static Uint32 next_big;
        if (getenv("HD_BIGALLOC") && SDL_GetTicks() >= next_big) { next_big = SDL_GetTicks() + 3000; hd_big_report(); }
        if (SDL_GetTicks() - last_report >= 10000) {
            HD_LOG("%.1f fps (presented frames)", g_frames / ((SDL_GetTicks() - last_report) / 1000.0f));
            g_frames = 0; last_report = SDL_GetTicks();
        }
        SDL_Delay(4);
    }
    if (lifecycle) lifecycle(env, NULL, JNI_TRUE);   // onPause: the game saves what it keeps for the background
    SDL_Delay(1500);                                  // give its main thread time to do it
    if (save_cache) save_cache();
    HD_LOG("quit");
    _exit(0);  // the game's threads are still in the guest code: do not run its destructors
}
