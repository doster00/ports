// rdloader: runs the Android build of Red Dead Redemption (com.netflix.NGP.Kamo, librdr.so) on aarch64 Linux.
// librdr.so is a NativeActivity (android_native_app_glue inside it) drawing with Vulkan, sound by AAudio
// (Oboe), data in the 6 install-time asset packs. This program is the Android side: gmloader-next's ELF
// loader and bionic->glibc bridges load libc++_shared.so and librdr.so, the Hades pieces give Vulkan
// (vk_bridge.cpp, vk_fake.inc), AAudio (android_shims.cpp) and the libc extras (libc_extra.cpp), and
// android_na.cpp gives ALooper/AInputQueue/AAssetManager. Here: the window, the NativeActivity life cycle
// and the controller, turned into Android key and motion events.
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
#include <algorithm>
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
#include "rd.h"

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
extern DynLibFunction symtable_android[];     // android_shims.cpp: log, properties, ANativeWindow, AAudio
extern DynLibFunction symtable_android_na[];  // android_na.cpp: looper, input, assets, configuration, packs
extern DynLibFunction symtable_hd_libc[];     // libc_extra.cpp: libc calls gmloader-next's table lacks
extern DynLibFunction symtable_hd_libm[];     // libm_table.cpp: the host's libm (same ABI)
void *hd_native_window(void);                 // android_shims.cpp

DynLibFunction *so_static_patches[32] = { NULL };
DynLibFunction *so_dynamic_libraries[32] = { NULL };
so_module *hd_loader_mod = nullptr;   // librdr.so: dladdr, dlopen("librdr.so"), backtraces (libc_extra.cpp)
const char *hd_loader_path = nullptr;
uintptr_t hd_game_img(void) { return hd_loader_mod ? hd_loader_mod->text_base : 0; }   // filemap= offsets

hd_config hd_cfg;
rd_config rd_cfg;
FILE *hd_logf = nullptr;
static SDL_Window *g_win;
static int g_frames;  // written by the game's render thread, read by the main loop
static volatile int g_quit;
void rd_request_quit(void) { g_quit = 1; }
SDL_Window *hd_window(void) { return g_win; }
extern int hd_fake_wsi;   // vk_bridge.cpp (vk_fake.inc): rd.cfg wsi=fake
void hd_drawable_size(int *w, int *h)
{
    if (hd_fake_wsi) {   // the game draws at rd.cfg width x height; hd_fake_show scales it to the screen
        if (hd_cfg.width > 0 && hd_cfg.height > 0) { *w = hd_cfg.width; *h = hd_cfg.height; }
        else SDL_GetWindowSize(g_win, w, h);
    } else SDL_Vulkan_GetDrawableSize(g_win, w, h);
}

// ---- wsi=fake (from Hades): the frame comes as host memory and goes to the screen through an SDL
// renderer (GLES on the kmsdrm console) owned by a display thread of its own
static SDL_Renderer *g_ren;
static SDL_Texture *g_tex;
static uint32_t g_tex_w, g_tex_h; static int32_t g_tex_fmt;
static std::mutex g_dmu;
static std::condition_variable g_dcv;
static const void *g_dpx; static uint32_t g_dw, g_dh; static int32_t g_dfmt; static bool g_dfull;
static void show_now(const void *px, uint32_t w, uint32_t h, int32_t format, bool release);

// rd.cfg showfps=1: frames shown per second, top left, in 3x5 block digits (no font needed)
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
    pthread_setname_np(pthread_self(), "rdDisplay");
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
static void display_release()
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
    // `touch /tmp/hdshot.now` saves the next frame to /tmp/hdshot.raw (kmsgrab does not see this path)
    static int shot_every = getenv("HD_SHOT") ? atoi(getenv("HD_SHOT")) : 0, shot_n, poll_n;
    bool asked = ++poll_n % 30 == 0 && access("/tmp/hdshot.now", F_OK) == 0;
    if (asked) unlink("/tmp/hdshot.now");
    if (asked || (shot_every > 0 && ++shot_n % shot_every == 0)) {
        if (FILE *f = fopen("/tmp/hdshot.raw.part", "wb")) {
            fwrite(px, 4, (size_t)w * h, f); fclose(f);
            rename("/tmp/hdshot.raw.part", "/tmp/hdshot.raw");
            HD_LOG("shot: %ux%u format %d", w, h, format);
        }
    }
    if (release) display_release();
    int ow, oh; SDL_GetRendererOutputSize(g_ren, &ow, &oh);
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

// ---- rd.cfg pin=1 (from Hades, 4 x A53): the two busiest threads get core 1 and core 2 to themselves,
// every other thread shares cores 0 and 3. Run every few seconds: new threads inherit their creator's core.
static int g_pin;
static int g_preset = -1;   // rd.cfg preset=N (hook_preset)
static float g_res_scale = 0;   // rd.cfg res_scale=1.0: the game draws res_scale x 720 lines (0: its own choice)
static void pin_threads(void)
{
    static std::map<int, unsigned long> last_ticks;
    static std::map<int, int> placed;
    struct T { int tid; std::string name; unsigned long dt; };
    std::vector<T> ts;
    char path[64];
    if (DIR *d = opendir("/proc/self/task")) {
        while (struct dirent *e = readdir(d)) {
            int tid = atoi(e->d_name); if (tid <= 0) continue;
            T t = { tid, "", 0 };
            snprintf(path, sizeof path, "/proc/self/task/%d/comm", tid);
            if (FILE *f = fopen(path, "r")) { char n[32] = ""; if (fgets(n, sizeof n, f)) t.name = n; fclose(f); }
            while (!t.name.empty() && t.name.back() == '\n') t.name.pop_back();
            snprintf(path, sizeof path, "/proc/self/task/%d/stat", tid);
            unsigned long ticks = 0;
            if (FILE *f = fopen(path, "r")) {
                char buf[512]; size_t n = fread(buf, 1, sizeof buf - 1, f); buf[n] = 0; fclose(f);
                char *p = strrchr(buf, ')'); unsigned long ut = 0, st = 0;
                if (p) sscanf(p + 2, "%*c %*d %*d %*d %*d %*d %*u %*u %*u %*u %*u %lu %lu", &ut, &st);
                ticks = ut + st;
            }
            t.dt = ticks - (last_ticks.count(tid) ? last_ticks[tid] : 0);
            last_ticks[tid] = ticks;
            ts.push_back(t);
        }
        closedir(d);
    }
    std::sort(ts.begin(), ts.end(), [](const T &a, const T &b) { return a.dt > b.dt; });
    for (size_t i = 0; i < ts.size(); i++) {
        int mask = i == 0 ? 0x2 : i == 1 ? 0x4 : 0x9;
        if (placed.count(ts[i].tid) && placed[ts[i].tid] == mask) continue;
        cpu_set_t cs; CPU_ZERO(&cs);
        for (int c = 0; c < 4; c++) if (mask >> c & 1) CPU_SET(c, &cs);
        if (sched_setaffinity(ts[i].tid, sizeof cs, &cs) == 0) {
            placed[ts[i].tid] = mask;
            if (mask != 0x9) HD_LOG("pin: %s (%d) -> core %d", ts[i].name.c_str(), ts[i].tid, mask == 0x2 ? 1 : 2);
        }
    }
}

// ---- natives registered with RegisterNatives (the patch in third_party/gmloader-next/jni/jni.cpp)
static std::map<std::string, void *> g_registered;
extern "C" void hd_on_register_natives(const JNINativeMethod *m, jint n)
{
    for (jint i = 0; i < n; i++) {
        g_registered[m[i].name] = m[i].fnPtr;
        HD_LOG("RegisterNatives: %s %s -> %p", m[i].name, m[i].signature, m[i].fnPtr);
    }
}

// ---- Java classes librdr.so looks up (docs/jni-strings.txt). gmloader-next's FindClass answers NULL for
// a class it does not know; these exist with no methods, so GetMethodID logs the name and answers NULL,
// and a call through a NULL method returns 0. Nothing here pretends a service (Netflix, AppsFlyer,
// cloud saves) answered: what the game does when they stay silent is for the device log to show.
static const ManagedMethod no_methods[] = {{}};
static const FieldId no_fields[] = {{}};
#define EMPTY_CLASS(var, path, name) static Class var = { path, name, no_methods, NULL, no_fields, 0 };
EMPTY_CLASS(cls_activity, "android/app/NativeActivity", "NativeActivity")
EMPTY_CLASS(cls_build_version, "android/os/Build$VERSION", "VERSION")
EMPTY_CLASS(cls_display, "android/view/Display", "Display")
EMPTY_CLASS(cls_wm, "android/view/WindowManager", "WindowManager")
EMPTY_CLASS(cls_choreo, "com/google/androidgamesdk/ChoreographerCallback", "ChoreographerCallback")
EMPTY_CLASS(cls_swappy, "com/google/androidgamesdk/SwappyDisplayManager", "SwappyDisplayManager")
EMPTY_CLASS(cls_appsflyer, "com/rockstargames/netflix/AppsFlyerSDKWrapper", "AppsFlyerSDKWrapper")
EMPTY_CLASS(cls_nfcloud, "com/rockstargames/netflix/NetflixSDKCloudSavesWrapper", "NetflixSDKCloudSavesWrapper")
EMPTY_CLASS(cls_nfsdk, "com/rockstargames/netflix/NetflixSDKWrapper", "NetflixSDKWrapper")
EMPTY_CLASS(cls_haptics, "com/rockstargames/rdr/Haptics", "Haptics")
EMPTY_CLASS(cls_vkbd, "com/rockstargames/rdr/RdrVirtualKeyboard", "RdrVirtualKeyboard")
EMPTY_CLASS(cls_file, "java/io/File", "File")
EMPTY_CLASS(cls_loader, "java/lang/ClassLoader", "ClassLoader")
EMPTY_CLASS(cls_locale, "java/util/Locale", "Locale")
static Class *g_classes[] = { &cls_activity, &cls_build_version, &cls_display, &cls_wm, &cls_choreo, &cls_swappy,
                              &cls_appsflyer, &cls_nfcloud, &cls_nfsdk, &cls_haptics, &cls_vkbd, &cls_file,
                              &cls_loader, &cls_locale };
class ActivityObject : public Object { public: Class *_getClass() { return &cls_activity; } };
static ActivityObject g_activity_obj;

static void register_classes(void)
{
    auto &reg = ClassRegistry::get_class_registry();
    for (Class *c : g_classes) {
        bool have = false;
        for (auto *r : reg) if (!strcmp(r->classpath, c->classpath)) have = true;
        if (!have) ClassRegistry::register_class(*c);
    }
}

// ---- NativeActivity (android/native_activity.h; same layout on aarch64 bionic and here)
struct ANativeActivity;
struct ANativeActivityCallbacks {
    void (*onStart)(ANativeActivity *);
    void (*onResume)(ANativeActivity *);
    void *(*onSaveInstanceState)(ANativeActivity *, size_t *outSize);
    void (*onPause)(ANativeActivity *);
    void (*onStop)(ANativeActivity *);
    void (*onDestroy)(ANativeActivity *);
    void (*onWindowFocusChanged)(ANativeActivity *, int hasFocus);
    void (*onNativeWindowCreated)(ANativeActivity *, void *window);
    void (*onNativeWindowResized)(ANativeActivity *, void *window);
    void (*onNativeWindowRedrawNeeded)(ANativeActivity *, void *window);
    void (*onNativeWindowDestroyed)(ANativeActivity *, void *window);
    void (*onInputQueueCreated)(ANativeActivity *, AInputQueue *queue);
    void (*onInputQueueDestroyed)(ANativeActivity *, AInputQueue *queue);
    void (*onContentRectChanged)(ANativeActivity *, const int32_t *rect);
    void (*onConfigurationChanged)(ANativeActivity *);
    void (*onLowMemory)(ANativeActivity *);
};
struct ANativeActivity {
    ANativeActivityCallbacks *callbacks;
    JavaVM *vm;
    JNIEnv *env;
    jobject clazz;
    const char *internalDataPath;
    const char *externalDataPath;
    int32_t sdkVersion;
    void *instance;
    AAssetManager *assetManager;
    const char *obbPath;
};
static ANativeActivityCallbacks g_callbacks;
static ANativeActivity g_act;
#define CB(name, ...) do { if (g_callbacks.name) { HD_LOG("activity: " #name); g_callbacks.name(&g_act, ##__VA_ARGS__); } } while (0)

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
        S(game_so) S(cxx_so) S(assets) S(files)
        I(swap_ab) I(audio_samples) I(log_min_prio) I(width) I(height) I(refresh)
        if (!strcmp(k, "lang")) { snprintf(rd_cfg.lang, sizeof rd_cfg.lang, "%.2s", v); continue; }
        if (!strcmp(k, "country")) { snprintf(rd_cfg.country, sizeof rd_cfg.country, "%.2s", v); continue; }
        if (!strcmp(k, "density")) { rd_cfg.density = atoi(v); continue; }
        if (!strcmp(k, "wsi")) { hd_fake_wsi = !strcmp(v, "fake"); continue; }
        if (!strcmp(k, "show")) { hd_fake_display = atoi(v); continue; }
        if (!strcmp(k, "texhalf")) { hd_texhalf = atoi(v); continue; }
        if (!strcmp(k, "vkblock")) { hd_vkblock = atoi(v); continue; }
        if (!strcmp(k, "filemap")) { hd_filemap_config(v); continue; }
        if (!strcmp(k, "pin")) { g_pin = atoi(v); continue; }
        if (!strcmp(k, "preset")) { g_preset = atoi(v); continue; }
        if (!strcmp(k, "res_scale")) { g_res_scale = (float)atof(v); continue; }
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
static void mkdirs(const std::string &p)
{
    for (size_t i = 1; i <= p.size(); i++)
        if (i == p.size() || p[i] == '/') mkdir(p.substr(0, i).c_str(), 0755);
}

// ---- operator new/delete: one allocator for both guests, librdr.so's (RAGE's), as on Android, where
// libc++_shared.so's weak new/delete give way to librdr.so's strong ones. Here libc++ is loaded first and
// would bind them to itself (malloc): a std::string made inside libc++ and freed by RAGE's delete ends in
// diagTerminate (seen 16/11/2026, during librdr.so's constructors). libc++'s are hooked to these, which
// find librdr.so's at the first call (its symbols are readable before its constructors run).
#include <new>
static void *rdr_sym(const char *name)
{
    so_module *m = hd_loader_mod;
    if (!m || !m->dynsym) return NULL;
    return (void *)so_symbol(m, name);
}
#define RDR_FN(var, name, ...) using var##_t = __VA_ARGS__; static var##_t var; if (!var) var = (var##_t)rdr_sym(name)
static ABI_ATTR void *nd_new(size_t n)          { RDR_FN(f, "_Znwm", void *(*)(size_t)); return f ? f(n) : malloc(n ? n : 1); }
static ABI_ATTR void *nd_new_arr(size_t n)      { RDR_FN(f, "_Znam", void *(*)(size_t)); return f ? f(n) : malloc(n ? n : 1); }
static ABI_ATTR void *nd_new_nt(size_t n, const std::nothrow_t &)     { return nd_new(n); }
static ABI_ATTR void *nd_new_arr_nt(size_t n, const std::nothrow_t &) { return nd_new_arr(n); }
static ABI_ATTR void *nd_new_al(size_t n, size_t al)
{
    RDR_FN(f, "_ZnwmSt11align_val_t", void *(*)(size_t, size_t));
    if (f) return f(n, al);
    void *p = NULL; return posix_memalign(&p, al < sizeof(void *) ? sizeof(void *) : al, n ? n : 1) ? NULL : p;
}
static ABI_ATTR void *nd_new_arr_al(size_t n, size_t al)
{
    RDR_FN(f, "_ZnamSt11align_val_t", void *(*)(size_t, size_t));
    return f ? f(n, al) : nd_new_al(n, al);
}
static ABI_ATTR void *nd_new_al_nt(size_t n, size_t al, const std::nothrow_t &)     { return nd_new_al(n, al); }
static ABI_ATTR void *nd_new_arr_al_nt(size_t n, size_t al, const std::nothrow_t &) { return nd_new_arr_al(n, al); }
static ABI_ATTR void nd_del(void *p)           { RDR_FN(f, "_ZdlPv", void (*)(void *)); if (f) f(p); else free(p); }
static ABI_ATTR void nd_del_arr(void *p)       { RDR_FN(f, "_ZdaPv", void (*)(void *)); if (f) f(p); else free(p); }
static ABI_ATTR void nd_del_sz(void *p, size_t)     { nd_del(p); }
static ABI_ATTR void nd_del_arr_sz(void *p, size_t) { nd_del_arr(p); }
static ABI_ATTR void nd_del_nt(void *p, const std::nothrow_t &)     { nd_del(p); }
static ABI_ATTR void nd_del_arr_nt(void *p, const std::nothrow_t &) { nd_del_arr(p); }
static ABI_ATTR void nd_del_al(void *p, size_t al)     { RDR_FN(f, "_ZdlPvSt11align_val_t", void (*)(void *, size_t)); if (f) f(p, al); else free(p); }
static ABI_ATTR void nd_del_arr_al(void *p, size_t al) { RDR_FN(f, "_ZdaPvSt11align_val_t", void (*)(void *, size_t)); if (f) f(p, al); else free(p); }
static ABI_ATTR void nd_del_sz_al(void *p, size_t, size_t al)     { nd_del_al(p, al); }
static ABI_ATTR void nd_del_arr_sz_al(void *p, size_t, size_t al) { nd_del_arr_al(p, al); }
static ABI_ATTR void nd_del_al_nt(void *p, size_t al, const std::nothrow_t &)     { nd_del_al(p, al); }
static ABI_ATTR void nd_del_arr_al_nt(void *p, size_t al, const std::nothrow_t &) { nd_del_arr_al(p, al); }
static void hook_cxx_newdelete(so_module *cxx)
{
    static const struct { const char *name; void *fn; } h[] = {
        { "_Znwm", (void *)&nd_new }, { "_Znam", (void *)&nd_new_arr },
        { "_ZnwmRKSt9nothrow_t", (void *)&nd_new_nt }, { "_ZnamRKSt9nothrow_t", (void *)&nd_new_arr_nt },
        { "_ZnwmSt11align_val_t", (void *)&nd_new_al }, { "_ZnamSt11align_val_t", (void *)&nd_new_arr_al },
        { "_ZnwmSt11align_val_tRKSt9nothrow_t", (void *)&nd_new_al_nt }, { "_ZnamSt11align_val_tRKSt9nothrow_t", (void *)&nd_new_arr_al_nt },
        { "_ZdlPv", (void *)&nd_del }, { "_ZdaPv", (void *)&nd_del_arr },
        { "_ZdlPvm", (void *)&nd_del_sz }, { "_ZdaPvm", (void *)&nd_del_arr_sz },
        { "_ZdlPvRKSt9nothrow_t", (void *)&nd_del_nt }, { "_ZdaPvRKSt9nothrow_t", (void *)&nd_del_arr_nt },
        { "_ZdlPvSt11align_val_t", (void *)&nd_del_al }, { "_ZdaPvSt11align_val_t", (void *)&nd_del_arr_al },
        { "_ZdlPvmSt11align_val_t", (void *)&nd_del_sz_al }, { "_ZdaPvmSt11align_val_t", (void *)&nd_del_arr_sz_al },
        { "_ZdlPvSt11align_val_tRKSt9nothrow_t", (void *)&nd_del_al_nt }, { "_ZdaPvSt11align_val_tRKSt9nothrow_t", (void *)&nd_del_arr_al_nt },
    };
    int n = 0;
    for (auto &e : h) if (so_symbol(cxx, e.name)) { hook_symbol(cxx, e.name, (uintptr_t)e.fn, 1); n++; }
    HD_LOG("libc++ new/delete: %d hooked to librdr.so's allocator", n);
}

// ---- the quality preset. librdr.so picks one from its device profiles ($/tune/config/deviceprofiles, by
// the phone's model); a console it does not know got the one that draws at 1.5 x 720p = 1920x1080, which
// the 1280x720 panel shows as black (VK_KHR_display has no scaler, Android's compositor does). rd.cfg
// preset=N puts the game's own preset N in its place, as its options menu would; -1 leaves the game's choice.
static ReentrantHook g_preset_hook;
static ABI_ATTR void preset_hook(int preset, int flag)   // static GraphicsOptions::SetPresetGraphicsOption(QualityPresetOption, bool)
{
    int use = g_preset >= 0 ? g_preset : (preset & 0xff);
    HD_LOG("quality preset: the game asked %d (flag %d), using %d", preset & 0xff, flag & 1, use);
    rehook_unhook(&g_preset_hook);
    ((void (*)(int, int))g_preset_hook.addr)(use, flag);
    rehook_hook(&g_preset_hook);
    // The preset carries the resolution scale: the game draws scale x 720 lines (d11::Engine_c::CalculateResolution)
    // and makes its swapchain that size. The default profile says 1.5 (1920x1080). rd.cfg res_scale=1.0 is
    // 1280x720. It lives in the options (GraphicsOptions::s_graphicsOptions + 108) and in the engine (+ 256).
    char *opt = (char *)so_symbol(hd_loader_mod, "_ZN4rage15GraphicsOptions17s_graphicsOptionsE");
    void **inst = (void **)so_symbol(hd_loader_mod, "_ZN3d118Engine_c11ms_instanceE");
    if (opt) HD_LOG("quality preset: scale %.2f in the options", *(float *)(opt + 108));
    if (g_res_scale > 0 && opt) {
        *(float *)(opt + 108) = g_res_scale;
        if (inst && *inst) *(float *)((char *)*inst + 256) = g_res_scale;
        HD_LOG("resolution scale set to %.2f (%d lines)", g_res_scale, (int)(g_res_scale * 720));
    }
}
static void hook_preset(so_module *game)
{
    uintptr_t a = so_symbol(game, "_ZN4rage15GraphicsOptions23SetPresetGraphicsOptionE19QualityPresetOptionb");
    if (!a) { HD_LOG("quality preset: SetPresetGraphicsOption not found"); return; }
    rehook_new(game, &g_preset_hook, a, (uintptr_t)&preset_hook);
    rehook_hook(&g_preset_hook);
}

static bool load_guest(so_module *m, const char *path)
{
    void *buf = NULL; size_t sz = 0;
    if (!io_load_file(path, &buf, &sz)) { HD_LOG("cannot read %s (run setup.sh first)", path); return false; }
    if (so_load(m, path, 0, buf, sz) != 0) { HD_LOG("so_load(%s) failed", path); return false; }
    HD_LOG("%s loaded at %p", path, (void *)m->text_base);
    return true;
}

// ---- controller -> Android (KeyEvent.KEYCODE_*, MotionEvent.AXIS_*)
enum { K_DPAD_UP = 19, K_DPAD_DOWN = 20, K_DPAD_LEFT = 21, K_DPAD_RIGHT = 22,
       K_A = 96, K_B = 97, K_X = 99, K_Y = 100, K_L1 = 102, K_R1 = 103, K_L2 = 104, K_R2 = 105,
       K_THUMBL = 106, K_THUMBR = 107, K_START = 108, K_SELECT = 109, K_MODE = 110 };
enum { AX_X = 0, AX_Y = 1, AX_Z = 11, AX_RZ = 14, AX_HAT_X = 15, AX_HAT_Y = 16, AX_LTRIGGER = 17, AX_RTRIGGER = 18,
       AX_GAS = 22, AX_BRAKE = 23 };
static int keycode_for(int b)
{
    switch (b) {
    case SDL_CONTROLLER_BUTTON_A: return hd_cfg.swap_ab ? K_B : K_A;
    case SDL_CONTROLLER_BUTTON_B: return hd_cfg.swap_ab ? K_A : K_B;
    case SDL_CONTROLLER_BUTTON_X: return hd_cfg.swap_ab ? K_Y : K_X;
    case SDL_CONTROLLER_BUTTON_Y: return hd_cfg.swap_ab ? K_X : K_Y;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return K_L1;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return K_R1;
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return K_THUMBL;
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return K_THUMBR;
    case SDL_CONTROLLER_BUTTON_START: return K_START;
    case SDL_CONTROLLER_BUTTON_BACK: return K_SELECT;
    case SDL_CONTROLLER_BUTTON_GUIDE: return K_MODE;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return K_DPAD_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return K_DPAD_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return K_DPAD_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return K_DPAD_RIGHT;
    }
    return -1;
}

int main(int argc, char **argv)
{
    program_name = argv[0];
    int logfd = dup(2);   // our log keeps the real stderr even if the guest redirects fd 2
    if (logfd >= 0 && (hd_logf = fdopen(logfd, "w"))) setvbuf(hd_logf, NULL, _IONBF, 0);
    setvbuf(stdout, NULL, _IOLBF, 0);   // the game's puts/printf: line by line, before a fatal error stops it
    const char *cfg = "rd.cfg";
    for (int i = 1; i < argc - 1; i++) if (!strcmp(argv[i], "-c")) cfg = argv[i + 1];
    load_config(cfg);

    // where Android would keep the app's files: all inside the port (libc_extra.cpp redirects /sdcard/...)
    static std::string files = absolute(hd_cfg.files);
    static std::string internal = files + "/data/com.netflix.NGP.Kamo/files";
    static std::string external = files + "/sdcard/Android/data/com.netflix.NGP.Kamo/files";
    static std::string obb = files + "/sdcard/Android/obb/com.netflix.NGP.Kamo";
    mkdirs(internal); mkdirs(external); mkdirs(obb);
    if (!rd_assets_load(hd_cfg.assets)) return 1;

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_HAPTIC) != 0) {
        HD_LOG("SDL_Init: %s", SDL_GetError()); return 1;
    }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_DisplayMode dm = {};
    if (SDL_GetDesktopDisplayMode(0, &dm) != 0) { dm.w = 1280; dm.h = 720; }
    HD_LOG("desktop %dx%d@%d", dm.w, dm.h, dm.refresh_rate);
    if (hd_cfg.width > 0 && hd_cfg.height > 0 && hd_fake_wsi) HD_LOG("render size %dx%d, scaled to the screen", hd_cfg.width, hd_cfg.height);
    g_win = SDL_CreateWindow("Red Dead Redemption", 0, 0, dm.w, dm.h,
                             (hd_fake_wsi ? (hd_fake_display ? SDL_WINDOW_OPENGL : 0) : SDL_WINDOW_VULKAN) | SDL_WINDOW_FULLSCREEN);
    if (!g_win) { HD_LOG("SDL_CreateWindow: %s", SDL_GetError()); return 1; }
    if (!hd_fake_wsi && !hd_vk_surface_ok(g_win)) {
        // lesson from Hades v1.0.1: some dArkOS builds have no Vulkan surface for the window
        HD_LOG("no Vulkan surface here: the frames go through the loader (wsi=fake)");
        SDL_DestroyWindow(g_win);
        hd_fake_wsi = 1;
        g_win = SDL_CreateWindow("Red Dead Redemption", 0, 0, dm.w, dm.h, (hd_fake_display ? SDL_WINDOW_OPENGL : 0) | SDL_WINDOW_FULLSCREEN);
        if (!g_win) { HD_LOG("SDL_CreateWindow: %s", SDL_GetError()); return 1; }
    }
    int dw, dh; hd_drawable_size(&dw, &dh);
    HD_LOG("window %dx%d", dw, dh);
    if (!hd_vk_init()) return 1;

    so_dynamic_libraries[0] = hd_vk_table();
    so_dynamic_libraries[1] = symtable_android_na;
    so_dynamic_libraries[2] = symtable_android;
    so_dynamic_libraries[3] = symtable_hd_libc;
    so_dynamic_libraries[4] = symtable_libc;
    so_dynamic_libraries[5] = symtable_hd_libm;
    so_dynamic_libraries[6] = symtable_zlib;
    so_dynamic_libraries[7] = NULL;
    if (getenv("HD_TRACE")) hd_trace_install(so_dynamic_libraries);

    register_classes();
    JavaVM *vm = NULL; JNIEnv *env = NULL;
    if (JNI_CreateJavaVM(&vm, &env, NULL) != JNI_OK) { HD_LOG("fake JNI init failed"); return 1; }

    // libc++_shared.so first: so_resolve_link finds librdr.so's std::__ndk1 imports in it
    static so_module cxx = {}, game = {};
    if (!load_guest(&cxx, hd_cfg.cxx_so)) return 1;
    hook_cxx_newdelete(&cxx);
    static std::string game_abs = absolute(hd_cfg.game_so);
    hd_loader_path = game_abs.c_str();
    hd_loader_mod = &game;   // set before so_load runs librdr.so's init_array
    if (!load_guest(&game, hd_cfg.game_so)) return 1;
    hook_preset(&game);
    if (auto onload = (jint (*)(JavaVM *, void *))so_symbol(&game, "JNI_OnLoad")) HD_LOG("JNI_OnLoad -> 0x%x", onload(vm, NULL));

    auto onCreate = (void (*)(ANativeActivity *, void *, size_t))so_symbol(&game, "ANativeActivity_onCreate");
    if (!onCreate) { HD_LOG("librdr.so has no ANativeActivity_onCreate"); return 1; }
    g_act.callbacks = &g_callbacks;
    g_act.vm = vm; g_act.env = env; g_act.clazz = (jobject)&g_activity_obj;
    g_act.internalDataPath = internal.c_str();
    g_act.externalDataPath = external.c_str();
    g_act.sdkVersion = RD_SDK;
    g_act.assetManager = rd_asset_manager();
    g_act.obbPath = obb.c_str();
    HD_LOG("ANativeActivity_onCreate");
    onCreate(&g_act, NULL, 0);   // the glue starts android_main on a thread of its own
    CB(onStart);
    CB(onResume);
    // On a phone the window comes a while after onResume. librdr.so's APP_CMD_INIT_WINDOW handler
    // (ANDROIDEngine_c::OnInitWindow) uses d11::Engine_c::ms_instance, made by android_main at its start:
    // sent at once it found it NULL (SIGSEGV, 16/11/2026). So: wait for the engine, then the window.
    if (auto inst = (void **)so_symbol(&game, "_ZN3d118Engine_c11ms_instanceE")) {
        Uint32 t0 = SDL_GetTicks();
        while (!__atomic_load_n(inst, __ATOMIC_ACQUIRE) && SDL_GetTicks() - t0 < 30000) SDL_Delay(10);
        HD_LOG("engine instance %p after %u ms", __atomic_load_n(inst, __ATOMIC_ACQUIRE), SDL_GetTicks() - t0);
    } else SDL_Delay(500);
    CB(onNativeWindowCreated, hd_native_window());
    CB(onInputQueueCreated, rd_input_queue());
    CB(onWindowFocusChanged, 1);

    SDL_GameController *pad = NULL;
    for (int i = 0; i < SDL_NumJoysticks() && !pad; i++)
        if (SDL_IsGameController(i)) pad = SDL_GameControllerOpen(i);
    HD_LOG("controller: %s", pad ? SDL_GameControllerName(pad) : "none");

    float axes[48] = {};
    bool select_down = false, start_down = false;
    Uint32 last_report = SDL_GetTicks();
    while (!g_quit) {
        SDL_Event e;
        bool moved = false;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT: g_quit = 1; break;
            case SDL_CONTROLLERDEVICEADDED:
                if (!pad) pad = SDL_GameControllerOpen(e.cdevice.which);
                break;
            case SDL_CONTROLLERBUTTONDOWN:
            case SDL_CONTROLLERBUTTONUP: {
                bool down = e.type == SDL_CONTROLLERBUTTONDOWN;
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_BACK) select_down = down;
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_START) start_down = down;
                if (select_down && start_down) { g_quit = 1; break; }   // Select+Start: exit
                int k = keycode_for(e.cbutton.button);
                if (k >= 0) rd_push_key(k, down);
                // the d-pad also as the hat axes, as Android reports most pads
                float hx = (float)(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) - SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT));
                float hy = (float)(SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN) - SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP));
                if (hx != axes[AX_HAT_X] || hy != axes[AX_HAT_Y]) { axes[AX_HAT_X] = hx; axes[AX_HAT_Y] = hy; moved = true; }
                break;
            }
            case SDL_CONTROLLERAXISMOTION: {
                float v = e.caxis.value / 32767.0f; if (v < -1) v = -1;   // Android: down positive, like SDL
                switch (e.caxis.axis) {
                case SDL_CONTROLLER_AXIS_LEFTX: axes[AX_X] = v; break;
                case SDL_CONTROLLER_AXIS_LEFTY: axes[AX_Y] = v; break;
                case SDL_CONTROLLER_AXIS_RIGHTX: axes[AX_Z] = v; break;
                case SDL_CONTROLLER_AXIS_RIGHTY: axes[AX_RZ] = v; break;
                case SDL_CONTROLLER_AXIS_TRIGGERLEFT: {
                    bool was = axes[AX_LTRIGGER] > 0.5f;
                    axes[AX_LTRIGGER] = axes[AX_BRAKE] = v;
                    if (was != (v > 0.5f)) rd_push_key(K_L2, v > 0.5f);
                    break; }
                case SDL_CONTROLLER_AXIS_TRIGGERRIGHT: {
                    bool was = axes[AX_RTRIGGER] > 0.5f;
                    axes[AX_RTRIGGER] = axes[AX_GAS] = v;
                    if (was != (v > 0.5f)) rd_push_key(K_R2, v > 0.5f);
                    break; }
                }
                moved = true;
                break;
            }
            }
        }
        if (moved) rd_push_axes(axes);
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
    // leaving as Android does when the app goes away: the game saves on pause
    CB(onWindowFocusChanged, 0);
    CB(onPause);
    SDL_Delay(1500);
    CB(onStop);
    HD_LOG("quit");
    _exit(0);   // the game's threads are still in the guest code: do not run its destructors
}
