// wdloader: runs the Android build of Well Dweller (com.welldweller.port) on aarch64 Linux.
// It loads libwelldweller_loader.so with gmloader-next's ELF loader and bionic bridges, plays the
// part of MainActivity (docs/jni-natives.txt) and feeds it SDL2's window, audio and controller.
// libwelldweller_loader.so loads the game module itself (libwelldweller_game.so) and reads romfs/.
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/stat.h>
#include <limits.h>
#include <string>

#include "platform.h"
#include "so_util.h"
#include "io_util.h"
#include "jni.h"
#include "jni_internals.h"
#include "khronos/gles2.h"
#include "compat/gmloader/configuration.h"
#include "wd.h"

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
extern DynLibFunction symtable_gles2[];
extern DynLibFunction symtable_egl[];
extern DynLibFunction symtable_wd_egl[];   // egl_bridge.cpp, first: window/context calls -> SDL
extern DynLibFunction symtable_android[];  // android_shims.cpp
extern DynLibFunction symtable_wd_libc[];  // libc_extra.cpp: libc calls gmloader-next's table lacks
extern DynLibFunction symtable_wd_libm[];  // libm_table.cpp: the host's libm (same ABI)

DynLibFunction *so_static_patches[32] = { NULL };
DynLibFunction *so_dynamic_libraries[32] = {
    symtable_wd_egl, symtable_android, symtable_wd_libc, symtable_libc, symtable_wd_libm, symtable_zlib,
    symtable_gles2, symtable_egl, NULL
};
so_module *wd_loader_mod = nullptr;
const char *wd_loader_path = nullptr;

wd_config wd_cfg;
FILE *wd_logf = nullptr;
static SDL_Window *g_win;
static SDL_GLContext g_gl;
static int g_frames;  // written by the game's render thread, read by the main loop
SDL_Window *wd_window(void) { return g_win; }
SDL_GLContext wd_glcontext(void) { return g_gl; }
void wd_drawable_size(int *w, int *h) { SDL_GL_GetDrawableSize(g_win, w, h); }
void wd_frame_done(void) { __atomic_fetch_add(&g_frames, 1, __ATOMIC_RELAXED); }

// ---- MainActivity's native methods, all static (descriptors in docs/jni-natives.txt)
typedef void     (*fn_SetActivity)(JNIEnv *, jclass, jobject);
typedef jboolean (*fn_Start)(JNIEnv *, jclass, jstring, jstring, jstring);
typedef void     (*fn_SetSurface)(JNIEnv *, jclass, jobject);
typedef void     (*fn_SetButton)(JNIEnv *, jclass, jlong, jboolean);
typedef void     (*fn_SetStick)(JNIEnv *, jclass, jint, jfloat, jfloat);
typedef void     (*fn_SetPaused)(JNIEnv *, jclass, jboolean);
typedef jboolean (*fn_IsRunning)(JNIEnv *, jclass);
#define JNAME(n) "Java_com_welldweller_port_MainActivity_" #n

static void load_config(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) { WD_LOG("no %s, using defaults", path); return; }
    char line[1024];
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (line[0] == '#' || !eq) continue;
        *eq = 0;
        char *k = line, *v = eq + 1;
        v[strcspn(v, "\r\n")] = 0;
#define S(name) if (!strcmp(k, #name)) { snprintf(wd_cfg.name, sizeof wd_cfg.name, "%s", v); continue; }
#define I(name) if (!strcmp(k, #name)) { wd_cfg.name = atoi(v); continue; }
        S(loader_so) S(game_so) S(romfs) S(save) S(start_order)
        I(swap_ab) I(audio_samples) I(log_min_prio) I(gles_major) I(gles_minor) I(vsync) I(width) I(height)
        WD_LOG("unknown key '%s' in %s", k, path);
    }
    fclose(f);
}

static std::string absolute(const char *p)
{
    if (p[0] == '/') return p;
    char cwd[PATH_MAX]; if (!getcwd(cwd, sizeof cwd)) return p;
    return std::string(cwd) + "/" + p;
}

// nn::hid::NpadButton bits (the loader logs them as "btn=0x%llx": check that log if a button is off)
enum { NP_A = 0, NP_B, NP_X, NP_Y, NP_STICK_L, NP_STICK_R, NP_L, NP_R, NP_ZL, NP_ZR, NP_PLUS, NP_MINUS,
       NP_LEFT, NP_UP, NP_RIGHT, NP_DOWN };

static int npad_bit(int sdl_button)
{
    // Positional by default: the button on the right is Switch A, as on a Switch pad.
    switch (sdl_button) {
    case SDL_CONTROLLER_BUTTON_A: return wd_cfg.swap_ab ? NP_A : NP_B;
    case SDL_CONTROLLER_BUTTON_B: return wd_cfg.swap_ab ? NP_B : NP_A;
    case SDL_CONTROLLER_BUTTON_X: return wd_cfg.swap_ab ? NP_X : NP_Y;
    case SDL_CONTROLLER_BUTTON_Y: return wd_cfg.swap_ab ? NP_Y : NP_X;
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return NP_STICK_L;
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return NP_STICK_R;
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return NP_L;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return NP_R;
    case SDL_CONTROLLER_BUTTON_START: return NP_PLUS;
    case SDL_CONTROLLER_BUTTON_BACK: return NP_MINUS;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return NP_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return NP_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return NP_RIGHT;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return NP_DOWN;
    }
    return -1;
}

int main(int argc, char **argv)
{
    program_name = argv[0];
    // keep the real stderr for our log before the guest gets a chance to redirect fd 2
    int logfd = dup(2);
    if (logfd >= 0 && (wd_logf = fdopen(logfd, "w"))) setvbuf(wd_logf, NULL, _IONBF, 0);
    const char *cfg = "wd.cfg";
    for (int i = 1; i < argc - 1; i++) if (!strcmp(argv[i], "-c")) cfg = argv[i + 1];
    load_config(cfg);
    mkdir(wd_cfg.save, 0755);

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER | SDL_INIT_HAPTIC) != 0) {
        WD_LOG("SDL_Init: %s", SDL_GetError()); return 1;
    }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_DisplayMode dm = {};
    if (SDL_GetDesktopDisplayMode(0, &dm) != 0) { dm.w = 1280; dm.h = 720; }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, wd_cfg.gles_major);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, wd_cfg.gles_minor);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    // Render size: the desktop mode, or a smaller mode from wd.cfg (width/height). On the RG52 Mini
    // the image's SDL2 offers scaled modes (960x540, 640x360...) that RGA scales onto the panel in
    // the same pass that rotates it, so a smaller mode is less GPU work for the same picture size.
    SDL_DisplayMode want = dm;
    {
        int n = SDL_GetNumDisplayModes(0);
        char list[512] = ""; size_t used = 0;
        for (int i = 0; i < n && used < sizeof list - 16; i++) {
            SDL_DisplayMode m; SDL_GetDisplayMode(0, i, &m);
            used += snprintf(list + used, sizeof list - used, "%dx%d@%d ", m.w, m.h, m.refresh_rate);
        }
        WD_LOG("display modes: %s(desktop %dx%d)", list, dm.w, dm.h);
        if (wd_cfg.width > 0 && wd_cfg.height > 0) {
            SDL_DisplayMode ask = dm; ask.w = wd_cfg.width; ask.h = wd_cfg.height;
            if (SDL_GetClosestDisplayMode(0, &ask, &want)) WD_LOG("render mode %dx%d (asked %dx%d)", want.w, want.h, wd_cfg.width, wd_cfg.height);
            else { WD_LOG("no mode close to %dx%d, using the desktop one", wd_cfg.width, wd_cfg.height); want = dm; }
        }
    }
    g_win = SDL_CreateWindow("Well Dweller", 0, 0, want.w, want.h, SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN);
    if (!g_win) { WD_LOG("SDL_CreateWindow: %s", SDL_GetError()); return 1; }
    if (want.w != dm.w || want.h != dm.h) SDL_SetWindowDisplayMode(g_win, &want);
    g_gl = SDL_GL_CreateContext(g_win);
    if (!g_gl) {
        WD_LOG("GLES %d.%d context failed (%s), trying 3.0", wd_cfg.gles_major, wd_cfg.gles_minor, SDL_GetError());
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        g_gl = SDL_GL_CreateContext(g_win);
        if (!g_gl) { WD_LOG("SDL_GL_CreateContext: %s", SDL_GetError()); return 1; }
    }
    SDL_GL_MakeCurrent(g_win, g_gl);
    SDL_GL_SetSwapInterval(wd_cfg.vsync);
    load_egl_funcs();
    load_gles2_funcs();
    wd_egl_capture();
    int dw, dh; wd_drawable_size(&dw, &dh);
    WD_LOG("window %dx%d, GL_RENDERER %s", dw, dh, (const char *)SDL_GL_GetProcAddress("glGetString")
           ? ((const char *(*)(unsigned))SDL_GL_GetProcAddress("glGetString"))(0x1F01) : "?");
    // The game makes the context current on its own render thread (eglMakeCurrent -> egl_bridge).
    SDL_GL_MakeCurrent(g_win, NULL);

    JavaVM *vm = NULL; JNIEnv *env = NULL;
    if (JNI_CreateJavaVM(&vm, &env, NULL) != JNI_OK) { WD_LOG("fake JNI init failed"); return 1; }

    void *buf = NULL; size_t sz = 0;
    if (!io_load_file(wd_cfg.loader_so, &buf, &sz)) { WD_LOG("cannot read %s (run setup.sh first)", wd_cfg.loader_so); return 1; }
    static so_module loader = {};
    static std::string loader_abs = absolute(wd_cfg.loader_so);
    wd_loader_path = loader_abs.c_str();
    wd_loader_mod = &loader;   // dladdr answers for it (libc_extra.cpp); set before so_load runs its init_array
    if (so_load(&loader, wd_cfg.loader_so, 0, buf, sz) != 0) { WD_LOG("so_load(%s) failed", wd_cfg.loader_so); return 1; }
    WD_LOG("%s loaded", wd_cfg.loader_so);
    auto JNI_OnLoad = (jint (*)(JavaVM *, void *))so_symbol(&loader, "JNI_OnLoad");
    if (JNI_OnLoad) JNI_OnLoad(vm, NULL);

    auto setActivity = (fn_SetActivity)so_symbol(&loader, JNAME(nativeSetActivity));
    auto start       = (fn_Start)so_symbol(&loader, JNAME(nativeStart));
    auto setSurface  = (fn_SetSurface)so_symbol(&loader, JNAME(nativeSetSurface));
    auto setButton   = (fn_SetButton)so_symbol(&loader, JNAME(nativeSetButton));
    auto setStick    = (fn_SetStick)so_symbol(&loader, JNAME(nativeSetStick));
    auto setPaused   = (fn_SetPaused)so_symbol(&loader, JNAME(nativeSetPaused));
    auto isRunning   = (fn_IsRunning)so_symbol(&loader, JNAME(nativeIsRunning));
    if (!start || !setSurface || !setButton || !isRunning) { WD_LOG("loader is missing a native method"); return 1; }

    // Stand-ins for the Java objects (MainActivity, Surface): real fake-JNI objects, so a
    // GetObjectClass/NewGlobalRef on them does not crash. Calls into Java show up in the log.
    jobject activity = env->NewStringUTF("com/welldweller/port/MainActivity");
    jobject surface = env->NewStringUTF("android/view/Surface");
    if (setActivity) setActivity(env, NULL, activity);

    // nativeStart's strings, in the order wd.cfg says (the APK passes romfs dir, save dir and the
    // game module's path: the order is our reading of the Java code, start_order fixes it if wrong)
    std::string paths[3], romfs = absolute(wd_cfg.romfs), save = absolute(wd_cfg.save), game = absolute(wd_cfg.game_so);
    char order[32]; snprintf(order, sizeof order, "%s", wd_cfg.start_order);
    int n = 0;
    for (char *t = strtok(order, ","); t && n < 3; t = strtok(NULL, ","), n++)
        paths[n] = !strcmp(t, "romfs") ? romfs : !strcmp(t, "save") ? save : game;
    WD_LOG("nativeStart(\"%s\", \"%s\", \"%s\")", paths[0].c_str(), paths[1].c_str(), paths[2].c_str());

    setSurface(env, NULL, surface);
    jboolean ok = start(env, NULL, env->NewStringUTF(paths[0].c_str()), env->NewStringUTF(paths[1].c_str()),
                        env->NewStringUTF(paths[2].c_str()));
    WD_LOG("nativeStart returned %d", ok);
    if (!ok) return 2;
    if (setPaused) setPaused(env, NULL, JNI_FALSE);

    SDL_GameController *pad = NULL;
    for (int i = 0; i < SDL_NumJoysticks() && !pad; i++)
        if (SDL_IsGameController(i)) pad = SDL_GameControllerOpen(i);
    WD_LOG("controller: %s", pad ? SDL_GameControllerName(pad) : "none");

    bool select_down = false, quit = false;
    Uint32 started = SDL_GetTicks(), last_report = started;
    float ax[4] = {};
    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT: quit = true; break;
            case SDL_CONTROLLERDEVICEADDED:
                if (!pad) pad = SDL_GameControllerOpen(e.cdevice.which);
                break;
            case SDL_CONTROLLERBUTTONDOWN:
            case SDL_CONTROLLERBUTTONUP: {
                bool down = e.type == SDL_CONTROLLERBUTTONDOWN;
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_BACK) select_down = down;
                if (down && select_down && e.cbutton.button == SDL_CONTROLLER_BUTTON_START) { quit = true; break; }  // Select+Start: exit
                int bit = npad_bit(e.cbutton.button);
                if (bit >= 0) setButton(env, NULL, (jlong)(1ULL << bit), down ? JNI_TRUE : JNI_FALSE);
                break;
            }
            case SDL_CONTROLLERAXISMOTION: {
                int a = e.caxis.axis; float v = e.caxis.value / 32767.0f;
                if (a == SDL_CONTROLLER_AXIS_TRIGGERLEFT || a == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) {
                    int bit = a == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? NP_ZL : NP_ZR;
                    setButton(env, NULL, (jlong)(1ULL << bit), v > 0.4f ? JNI_TRUE : JNI_FALSE);
                } else if (a < 4) {
                    ax[a] = v;
                    // stick 0 = left, 1 = right; up is positive on a Switch, negative in SDL
                    if (setStick) setStick(env, NULL, a / 2, ax[a / 2 * 2], -ax[a / 2 * 2 + 1]);
                }
                break;
            }
            }
        }
        if (SDL_GetTicks() - started > 5000 && !isRunning(env, NULL)) { WD_LOG("game stopped (nativeIsRunning false)"); break; }
        if (SDL_GetTicks() - last_report >= 10000) {
            WD_LOG("%.1f fps", g_frames / ((SDL_GetTicks() - last_report) / 1000.0f));
            g_frames = 0; last_report = SDL_GetTicks();
        }
        SDL_Delay(4);
    }
    if (setPaused) setPaused(env, NULL, JNI_TRUE);
    _exit(0);  // the game's threads are still in the guest code: do not run its destructors
}
