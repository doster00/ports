// The NativeActivity side of Android that librdr.so expects (docs/imports.txt), new for this port:
//   ALooper / AInputQueue / AInputEvent  - android_native_app_glue inside librdr.so polls these
//   AAssetManager / AAsset               - the game's assets, read straight out of the player's rdr.apks
//                                          through assets.idx (setup.sh): every entry there is stored
//                                          (not compressed), so an asset is a byte range of that file
//   AConfiguration                       - language/country (rd.cfg lang=, country=), density
//   ANativeActivity_*                    - window flags/format, finish
//   AssetPackManager_* (Play Core)       - the 6 install-time packs are already "in the APK": the
//                                          splits inside rdr.apks, indexed with the rest
//   slCreateEngine / SL_IID_*            - OpenSL answers "unsupported": the game's Oboe uses AAudio
//                                          (android_shims.cpp), as Hades did
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <sys/stat.h>
#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "platform.h"
#include "so_util.h"
#include "hd.h"
#include "rd.h"

// ================================================================== ALooper
enum { ALOOPER_POLL_WAKE = -1, ALOOPER_POLL_CALLBACK = -2, ALOOPER_POLL_TIMEOUT = -3, ALOOPER_POLL_ERROR = -4 };
enum { ALOOPER_EVENT_INPUT = 1, ALOOPER_EVENT_OUTPUT = 2, ALOOPER_EVENT_ERROR = 4, ALOOPER_EVENT_HANGUP = 8 };
typedef int (*ALooper_callbackFunc)(int fd, int events, void *data);

struct ALooper {
    int ep = -1, wake = -1;
    struct Fd { int ident, events; ALooper_callbackFunc cb; void *data; };
    std::map<int, Fd> fds;
    std::mutex mu;
};
static thread_local ALooper *t_looper;

static ALooper *looper_new(void)
{
    ALooper *l = new ALooper();
    l->ep = epoll_create1(EPOLL_CLOEXEC);
    l->wake = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    epoll_event ev = {}; ev.events = EPOLLIN; ev.data.fd = l->wake;
    epoll_ctl(l->ep, EPOLL_CTL_ADD, l->wake, &ev);
    return l;
}
static ABI_ATTR ALooper *ALooper_prepare(int opts) { (void)opts; if (!t_looper) t_looper = looper_new(); return t_looper; }
static ABI_ATTR ALooper *ALooper_forThread(void) { return t_looper; }
static ABI_ATTR void ALooper_acquire(ALooper *) {}
static ABI_ATTR void ALooper_release(ALooper *) {}
static ABI_ATTR void ALooper_wake(ALooper *l) { uint64_t one = 1; if (l && write(l->wake, &one, 8) < 0) {} }

static ABI_ATTR int ALooper_addFd(ALooper *l, int fd, int ident, int events, ALooper_callbackFunc cb, void *data)
{
    if (!l || fd < 0) return -1;
    std::lock_guard<std::mutex> g(l->mu);
    epoll_event ev = {};
    ev.events = (events & ALOOPER_EVENT_INPUT ? EPOLLIN : 0) | (events & ALOOPER_EVENT_OUTPUT ? EPOLLOUT : 0);
    ev.data.fd = fd;
    bool had = l->fds.count(fd);
    if (epoll_ctl(l->ep, had ? EPOLL_CTL_MOD : EPOLL_CTL_ADD, fd, &ev) != 0) {
        HD_LOG("ALooper_addFd(%d): %s", fd, strerror(errno)); return -1;
    }
    l->fds[fd] = { cb ? ALOOPER_POLL_CALLBACK : ident, events, cb, data };
    return 1;
}
static ABI_ATTR int ALooper_removeFd(ALooper *l, int fd)
{
    if (!l) return -1;
    std::lock_guard<std::mutex> g(l->mu);
    if (!l->fds.erase(fd)) return 0;
    epoll_ctl(l->ep, EPOLL_CTL_DEL, fd, NULL);
    return 1;
}

static int poll_once(int timeout, int *outFd, int *outEvents, void **outData)
{
    ALooper *l = t_looper;
    if (!l) { if (timeout > 0) usleep(timeout * 1000); return ALOOPER_POLL_TIMEOUT; }
    epoll_event evs[16];
    int n = epoll_wait(l->ep, evs, 16, timeout);
    if (n < 0) return errno == EINTR ? ALOOPER_POLL_WAKE : ALOOPER_POLL_ERROR;
    if (n == 0) return ALOOPER_POLL_TIMEOUT;
    int result = ALOOPER_POLL_WAKE;
    for (int i = 0; i < n; i++) {
        int fd = evs[i].data.fd;
        int events = (evs[i].events & EPOLLIN ? ALOOPER_EVENT_INPUT : 0) | (evs[i].events & EPOLLOUT ? ALOOPER_EVENT_OUTPUT : 0) |
                     (evs[i].events & EPOLLERR ? ALOOPER_EVENT_ERROR : 0) | (evs[i].events & EPOLLHUP ? ALOOPER_EVENT_HANGUP : 0);
        if (fd == l->wake) { uint64_t v; if (read(l->wake, &v, 8) < 0) {} continue; }
        ALooper::Fd e;
        { std::lock_guard<std::mutex> g(l->mu); auto it = l->fds.find(fd); if (it == l->fds.end()) continue; e = it->second; }
        if (e.cb) {
            if (e.cb(fd, events, e.data) == 0) ALooper_removeFd(l, fd);
            result = ALOOPER_POLL_CALLBACK;
            continue;
        }
        // an ident: hand it back now (epoll is level-triggered, the others come on the next call)
        if (outFd) *outFd = fd;
        if (outEvents) *outEvents = events;
        if (outData) *outData = e.data;
        return e.ident;
    }
    return result;
}
static ABI_ATTR int ALooper_pollOnce(int timeout, int *outFd, int *outEvents, void **outData)
{
    return poll_once(timeout, outFd, outEvents, outData);
}
static ABI_ATTR int ALooper_pollAll(int timeout, int *outFd, int *outEvents, void **outData)
{
    for (;;) {
        int r = poll_once(timeout, outFd, outEvents, outData);
        if (r != ALOOPER_POLL_CALLBACK) return r;
    }
}

// ================================================================== input events and queue
enum { AINPUT_EVENT_TYPE_KEY = 1, AINPUT_EVENT_TYPE_MOTION = 2 };
struct AInputEvent {
    int32_t type, source, device, action, flags, keycode, meta, repeat;
    float axes[48];
    int64_t time_ns;
};
struct AInputQueue {
    std::mutex mu;
    std::deque<AInputEvent *> q;
    int efd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    ALooper *looper = nullptr;
};
static AInputQueue g_queue;
AInputQueue *rd_input_queue(void) { return &g_queue; }

static int64_t now_ns(void) { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return (int64_t)t.tv_sec * 1000000000LL + t.tv_nsec; }

static void queue_push(AInputEvent *e)
{
    std::lock_guard<std::mutex> g(g_queue.mu);
    if (g_queue.q.size() > 256) { delete g_queue.q.front(); g_queue.q.pop_front(); }   // nobody reading yet
    g_queue.q.push_back(e);
    uint64_t one = 1; if (write(g_queue.efd, &one, 8) < 0) {}
}
void rd_push_key(int keycode, bool down)
{
    AInputEvent *e = new AInputEvent();
    e->type = AINPUT_EVENT_TYPE_KEY; e->source = RD_SOURCE_GAMEPAD; e->device = RD_DEVICE_ID;
    e->action = down ? 0 : 1; e->keycode = keycode; e->time_ns = now_ns();
    queue_push(e);
}
void rd_push_axes(const float *axes48)
{
    AInputEvent *e = new AInputEvent();
    e->type = AINPUT_EVENT_TYPE_MOTION; e->source = RD_SOURCE_JOYSTICK; e->device = RD_DEVICE_ID;
    e->action = 2; /* AMOTION_EVENT_ACTION_MOVE */ e->time_ns = now_ns();
    memcpy(e->axes, axes48, sizeof e->axes);
    queue_push(e);
}

static ABI_ATTR void AInputQueue_attachLooper(AInputQueue *q, ALooper *l, int ident, ALooper_callbackFunc cb, void *data)
{
    q->looper = l;
    ALooper_addFd(l, q->efd, ident, ALOOPER_EVENT_INPUT, cb, data);
    HD_LOG("input queue attached (ident %d)", ident);
}
static ABI_ATTR void AInputQueue_detachLooper(AInputQueue *q) { if (q->looper) ALooper_removeFd(q->looper, q->efd); q->looper = nullptr; }
static ABI_ATTR int32_t AInputQueue_hasEvents(AInputQueue *q) { std::lock_guard<std::mutex> g(q->mu); return q->q.empty() ? 0 : 1; }
static ABI_ATTR int32_t AInputQueue_getEvent(AInputQueue *q, AInputEvent **out)
{
    std::lock_guard<std::mutex> g(q->mu);
    if (q->q.empty()) { uint64_t v; if (read(q->efd, &v, 8) < 0) {} return -11; /* -EAGAIN */ }
    *out = q->q.front(); q->q.pop_front();
    if (q->q.empty()) { uint64_t v; if (read(q->efd, &v, 8) < 0) {} }
    return 0;
}
static ABI_ATTR int32_t AInputQueue_preDispatchEvent(AInputQueue *, AInputEvent *) { return 0; }
static ABI_ATTR void AInputQueue_finishEvent(AInputQueue *, AInputEvent *e, int handled) { (void)handled; delete e; }

static ABI_ATTR int32_t AInputEvent_getType(const AInputEvent *e) { return e->type; }
static ABI_ATTR int32_t AInputEvent_getDeviceId(const AInputEvent *e) { return e->device; }
static ABI_ATTR int32_t AInputEvent_getSource(const AInputEvent *e) { return e->source; }
static ABI_ATTR int32_t AKeyEvent_getAction(const AInputEvent *e) { return e->action; }
static ABI_ATTR int32_t AKeyEvent_getFlags(const AInputEvent *e) { return e->flags; }
static ABI_ATTR int32_t AKeyEvent_getKeyCode(const AInputEvent *e) { return e->keycode; }
static ABI_ATTR int32_t AKeyEvent_getScanCode(const AInputEvent *) { return 0; }
static ABI_ATTR int32_t AKeyEvent_getMetaState(const AInputEvent *e) { return e->meta; }
static ABI_ATTR int32_t AKeyEvent_getRepeatCount(const AInputEvent *e) { return e->repeat; }
static ABI_ATTR int64_t AKeyEvent_getEventTime(const AInputEvent *e) { return e->time_ns; }
static ABI_ATTR int64_t AKeyEvent_getDownTime(const AInputEvent *e) { return e->time_ns; }
static ABI_ATTR int32_t AMotionEvent_getAction(const AInputEvent *e) { return e->action; }
static ABI_ATTR int32_t AMotionEvent_getFlags(const AInputEvent *) { return 0; }
static ABI_ATTR int32_t AMotionEvent_getMetaState(const AInputEvent *) { return 0; }
static ABI_ATTR int32_t AMotionEvent_getButtonState(const AInputEvent *) { return 0; }
static ABI_ATTR int32_t AMotionEvent_getEdgeFlags(const AInputEvent *) { return 0; }
static ABI_ATTR int64_t AMotionEvent_getEventTime(const AInputEvent *e) { return e->time_ns; }
static ABI_ATTR int64_t AMotionEvent_getDownTime(const AInputEvent *e) { return e->time_ns; }
static ABI_ATTR size_t AMotionEvent_getPointerCount(const AInputEvent *) { return 1; }
static ABI_ATTR int32_t AMotionEvent_getPointerId(const AInputEvent *, size_t) { return 0; }
static ABI_ATTR int32_t AMotionEvent_getToolType(const AInputEvent *, size_t) { return 0; }
static ABI_ATTR float AMotionEvent_getX(const AInputEvent *e, size_t) { return e->axes[0]; }
static ABI_ATTR float AMotionEvent_getY(const AInputEvent *e, size_t) { return e->axes[1]; }
static ABI_ATTR float AMotionEvent_getRawX(const AInputEvent *e, size_t) { return e->axes[0]; }
static ABI_ATTR float AMotionEvent_getRawY(const AInputEvent *e, size_t) { return e->axes[1]; }
static ABI_ATTR float AMotionEvent_getPressure(const AInputEvent *, size_t) { return 1.0f; }
static ABI_ATTR float AMotionEvent_getSize(const AInputEvent *, size_t) { return 0.0f; }
static ABI_ATTR size_t AMotionEvent_getHistorySize(const AInputEvent *) { return 0; }
static ABI_ATTR float AMotionEvent_getAxisValue(const AInputEvent *e, int32_t axis, size_t)
{
    return axis >= 0 && axis < 48 ? e->axes[axis] : 0.0f;
}

// ================================================================== assets (assets.idx over rdr.apks)
struct AssetEntry { int src; int64_t off, size; };
static std::unordered_map<std::string, AssetEntry> g_assets;
static std::vector<int> g_srcfd;        // one fd per source file named in assets.idx
static std::vector<std::string> g_names;
struct AAssetManager { int magic; };
static AAssetManager g_am = { 0x52444d41 };
AAssetManager *rd_asset_manager(void) { return &g_am; }

// assets.idx: "@<file>" lines name the sources (index 0, 1, ...), then "<src>\t<offset>\t<size>\t<name>"
bool rd_assets_load(const char *idx)
{
    FILE *f = fopen(idx, "r");
    if (!f) { HD_LOG("assets: no %s (run setup.sh)", idx); return false; }
    char line[4096];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] == '@') {
            int fd = open(line + 1, O_RDONLY | O_CLOEXEC);
            if (fd < 0) { HD_LOG("assets: cannot open %s: %s", line + 1, strerror(errno)); fclose(f); return false; }
            g_srcfd.push_back(fd);
            continue;
        }
        int src; long long off, size; int used = 0;
        if (sscanf(line, "%d\t%lld\t%lld\t%n", &src, &off, &size, &used) != 3 || !used) continue;
        if (src < 0 || src >= (int)g_srcfd.size()) continue;
        std::string name(line + used);
        if (!g_assets.count(name)) { g_assets[name] = { src, off, size }; g_names.push_back(name); }
    }
    fclose(f);
    HD_LOG("assets: %zu entries from %zu file(s)", g_assets.size(), g_srcfd.size());
    return !g_assets.empty();
}

struct AAsset { AssetEntry e; int64_t pos; };
static ABI_ATTR AAsset *AAssetManager_open(AAssetManager *, const char *name, int mode)
{
    (void)mode;
    if (!name) return NULL;
    while (name[0] == '/' || (name[0] == '.' && name[1] == '/')) name += name[0] == '/' ? 1 : 2;
    auto it = g_assets.find(name);
    if (it == g_assets.end()) {
        static int misses; if (misses++ < 64) HD_LOG("AAssetManager_open(\"%s\") -> not found", name);
        return NULL;
    }
    static int opens; if (getenv("RD_ASSETLOG") || opens++ < 16) HD_LOG("asset: %s (%lld bytes)", name, (long long)it->second.size);
    return new AAsset{ it->second, 0 };
}
static ABI_ATTR void AAsset_close(AAsset *a) { delete a; }
static ABI_ATTR int AAsset_read(AAsset *a, void *buf, size_t count)
{
    int64_t left = a->e.size - a->pos;
    if (left <= 0) return 0;
    if ((int64_t)count > left) count = (size_t)left;
    if (count > 0x7fffffff) count = 0x7fffffff;
    ssize_t n = pread(g_srcfd[a->e.src], buf, count, a->e.off + a->pos);
    if (n < 0) return -1;
    a->pos += n;
    return (int)n;
}
static ABI_ATTR int64_t AAsset_seek64(AAsset *a, int64_t off, int whence)
{
    int64_t p = whence == SEEK_SET ? off : whence == SEEK_CUR ? a->pos + off : whence == SEEK_END ? a->e.size + off : -1;
    if (p < 0 || p > a->e.size) return -1;
    return a->pos = p;
}
static ABI_ATTR long AAsset_seek(AAsset *a, long off, int whence) { return (long)AAsset_seek64(a, off, whence); }
static ABI_ATTR int64_t AAsset_getLength64(AAsset *a) { return a->e.size; }
static ABI_ATTR long AAsset_getLength(AAsset *a) { return (long)a->e.size; }
static ABI_ATTR int64_t AAsset_getRemainingLength64(AAsset *a) { return a->e.size - a->pos; }
static ABI_ATTR long AAsset_getRemainingLength(AAsset *a) { return (long)(a->e.size - a->pos); }
static ABI_ATTR int AAsset_isAllocated(AAsset *) { return 0; }
static ABI_ATTR const void *AAsset_getBuffer(AAsset *a) { HD_LOG("AAsset_getBuffer (%lld bytes): not provided", (long long)a->e.size); return NULL; }
// a byte range of the source file: what Android gives for uncompressed assets
static ABI_ATTR int AAsset_openFileDescriptor64(AAsset *a, int64_t *start, int64_t *len)
{
    int fd = dup(g_srcfd[a->e.src]);
    if (fd >= 0) { *start = a->e.off; *len = a->e.size; }
    return fd;
}
static ABI_ATTR int AAsset_openFileDescriptor(AAsset *a, long *start, long *len)
{
    int64_t s, l; int fd = AAsset_openFileDescriptor64(a, &s, &l);
    if (fd >= 0) { *start = (long)s; *len = (long)l; }
    return fd;
}
struct AAssetDir { std::string prefix; size_t i; };
static ABI_ATTR AAssetDir *AAssetManager_openDir(AAssetManager *, const char *dir)
{
    std::string p = dir ? dir : "";
    while (!p.empty() && p.back() == '/') p.pop_back();
    if (!p.empty()) p += "/";
    return new AAssetDir{ p, 0 };
}
static ABI_ATTR const char *AAssetDir_getNextFileName(AAssetDir *d)
{
    // files directly in the folder (Android lists no subfolders here)
    while (d->i < g_names.size()) {
        const std::string &n = g_names[d->i++];
        if (n.compare(0, d->prefix.size(), d->prefix)) continue;
        const char *rest = n.c_str() + d->prefix.size();
        if (!strchr(rest, '/')) return rest;
    }
    return NULL;
}
static ABI_ATTR void AAssetDir_rewind(AAssetDir *d) { d->i = 0; }
static ABI_ATTR void AAssetDir_close(AAssetDir *d) { delete d; }

// ================================================================== AConfiguration
struct AConfiguration { char lang[2], country[2]; int32_t density; };
static ABI_ATTR AConfiguration *AConfiguration_new(void)
{
    AConfiguration *c = new AConfiguration();
    memcpy(c->lang, rd_cfg.lang, 2); memcpy(c->country, rd_cfg.country, 2); c->density = rd_cfg.density;
    return c;
}
static ABI_ATTR void AConfiguration_delete(AConfiguration *c) { delete c; }
static ABI_ATTR void AConfiguration_fromAssetManager(AConfiguration *c, AAssetManager *)
{
    memcpy(c->lang, rd_cfg.lang, 2); memcpy(c->country, rd_cfg.country, 2); c->density = rd_cfg.density;
}
static ABI_ATTR void AConfiguration_getLanguage(AConfiguration *c, char *out) { memcpy(out, c->lang, 2); }
static ABI_ATTR void AConfiguration_getCountry(AConfiguration *c, char *out) { memcpy(out, c->country, 2); }
static ABI_ATTR int32_t AConfiguration_getDensity(AConfiguration *c) { return c->density; }
static ABI_ATTR int32_t AConfiguration_getOrientation(AConfiguration *) { return 2; /* landscape */ }
static ABI_ATTR int32_t AConfiguration_getSdkVersion(AConfiguration *) { return RD_SDK; }
static ABI_ATTR int32_t AConfiguration_getScreenSize(AConfiguration *) { return 2; /* normal */ }
static ABI_ATTR int32_t AConfiguration_getTouchscreen(AConfiguration *) { return 1; /* notouch */ }
static ABI_ATTR int32_t AConfiguration_getKeyboard(AConfiguration *) { return 1; /* nokeys */ }
static ABI_ATTR int32_t AConfiguration_getNavigation(AConfiguration *) { return 1; }
static ABI_ATTR int32_t AConfiguration_getUiModeType(AConfiguration *) { return 1; }

// ================================================================== ANativeActivity_*
static ABI_ATTR void ANativeActivity_setWindowFlags(void *, uint32_t add, uint32_t remove) { HD_LOG("ANativeActivity_setWindowFlags(+0x%x, -0x%x)", add, remove); }
static ABI_ATTR void ANativeActivity_setWindowFormat(void *, int32_t fmt) { HD_LOG("ANativeActivity_setWindowFormat(%d)", fmt); }
static ABI_ATTR void ANativeActivity_finish(void *) { HD_LOG("ANativeActivity_finish: the game asked to quit"); rd_request_quit(); }
static ABI_ATTR void ANativeActivity_showSoftInput(void *, uint32_t) { HD_LOG("ANativeActivity_showSoftInput (no keyboard here)"); }
static ABI_ATTR void ANativeActivity_hideSoftInput(void *, uint32_t) {}

// ================================================================== Play Core asset packs (C API)
enum { ASSET_PACK_NO_ERROR = 0 };
enum { ASSET_PACK_DOWNLOAD_COMPLETED = 4 };
enum { ASSET_PACK_STORAGE_APK = 1 };
struct AssetPackDownloadState { int32_t status; };
struct AssetPackLocation { int32_t method; };
static ABI_ATTR int AssetPackManager_init(void *, void *) { HD_LOG("AssetPackManager_init: packs are in rdr.apks"); return ASSET_PACK_NO_ERROR; }
static ABI_ATTR void AssetPackManager_destroy(void) {}
static ABI_ATTR int AssetPackManager_onPause(void) { return ASSET_PACK_NO_ERROR; }
static ABI_ATTR int AssetPackManager_onResume(void) { return ASSET_PACK_NO_ERROR; }
static ABI_ATTR int AssetPackManager_requestDownload(const char **packs, size_t n)
{
    for (size_t i = 0; i < n; i++) HD_LOG("AssetPackManager_requestDownload(%s): already here", packs[i]);
    return ASSET_PACK_NO_ERROR;
}
static ABI_ATTR int AssetPackManager_cancelDownload(const char **, size_t) { return ASSET_PACK_NO_ERROR; }
static ABI_ATTR int AssetPackManager_requestRemoval(const char *) { return ASSET_PACK_NO_ERROR; }
static ABI_ATTR int AssetPackManager_getDownloadState(const char *name, AssetPackDownloadState **out)
{
    static int said; if (said++ < 12) HD_LOG("AssetPackManager_getDownloadState(%s): completed", name ? name : "?");
    *out = new AssetPackDownloadState{ ASSET_PACK_DOWNLOAD_COMPLETED };
    return ASSET_PACK_NO_ERROR;
}
static ABI_ATTR int32_t AssetPackDownloadState_getStatus(AssetPackDownloadState *s) { return s->status; }
static ABI_ATTR uint64_t AssetPackDownloadState_getBytesDownloaded(AssetPackDownloadState *) { return 1; }
static ABI_ATTR uint64_t AssetPackDownloadState_getTotalBytesToDownload(AssetPackDownloadState *) { return 1; }
static ABI_ATTR void AssetPackDownloadState_destroy(AssetPackDownloadState *s) { delete s; }
static ABI_ATTR int AssetPackManager_getAssetPackLocation(const char *name, AssetPackLocation **out)
{
    static int said; if (said++ < 12) HD_LOG("AssetPackManager_getAssetPackLocation(%s): in the APK", name ? name : "?");
    *out = new AssetPackLocation{ ASSET_PACK_STORAGE_APK };
    return ASSET_PACK_NO_ERROR;
}
static ABI_ATTR int32_t AssetPackLocation_getStorageMethod(AssetPackLocation *l) { return l->method; }
static ABI_ATTR const char *AssetPackLocation_getAssetsPath(AssetPackLocation *) { return NULL; }
static ABI_ATTR void AssetPackLocation_destroy(AssetPackLocation *l) { delete l; }
static ABI_ATTR int AssetPackManager_getShowConfirmationDialogStatus(int32_t *status) { if (status) *status = 0; return ASSET_PACK_NO_ERROR; }
static ABI_ATTR int AssetPackManager_showConfirmationDialog(void *) { return ASSET_PACK_NO_ERROR; }

// ================================================================== OpenSL ES: not here
static int sl_dummy;
static const void *sl_iid_engine = &sl_dummy, *sl_iid_bufferqueue = &sl_dummy, *sl_iid_play = &sl_dummy;
static ABI_ATTR int32_t slCreateEngine(void **engine, uint32_t, const void *, uint32_t, const void *, const void *)
{
    HD_LOG("slCreateEngine: OpenSL not provided (AAudio is)");
    if (engine) *engine = NULL;
    return 12;   // SL_RESULT_FEATURE_UNSUPPORTED
}

#define F(name) { #name, (uintptr_t)&name }
DynLibFunction symtable_android_na[] = {
    F(ALooper_prepare), F(ALooper_forThread), F(ALooper_acquire), F(ALooper_release), F(ALooper_wake),
    F(ALooper_addFd), F(ALooper_removeFd), F(ALooper_pollOnce), F(ALooper_pollAll),
    F(AInputQueue_attachLooper), F(AInputQueue_detachLooper), F(AInputQueue_hasEvents), F(AInputQueue_getEvent),
    F(AInputQueue_preDispatchEvent), F(AInputQueue_finishEvent),
    F(AInputEvent_getType), F(AInputEvent_getDeviceId), F(AInputEvent_getSource),
    F(AKeyEvent_getAction), F(AKeyEvent_getFlags), F(AKeyEvent_getKeyCode), F(AKeyEvent_getScanCode),
    F(AKeyEvent_getMetaState), F(AKeyEvent_getRepeatCount), F(AKeyEvent_getEventTime), F(AKeyEvent_getDownTime),
    F(AMotionEvent_getAction), F(AMotionEvent_getFlags), F(AMotionEvent_getMetaState), F(AMotionEvent_getButtonState),
    F(AMotionEvent_getEdgeFlags), F(AMotionEvent_getEventTime), F(AMotionEvent_getDownTime),
    F(AMotionEvent_getPointerCount), F(AMotionEvent_getPointerId), F(AMotionEvent_getToolType),
    F(AMotionEvent_getX), F(AMotionEvent_getY), F(AMotionEvent_getRawX), F(AMotionEvent_getRawY),
    F(AMotionEvent_getPressure), F(AMotionEvent_getSize), F(AMotionEvent_getHistorySize), F(AMotionEvent_getAxisValue),
    F(AAssetManager_open), F(AAsset_close), F(AAsset_read), F(AAsset_seek64), F(AAsset_seek),
    F(AAsset_getLength64), F(AAsset_getLength), F(AAsset_getRemainingLength64), F(AAsset_getRemainingLength),
    F(AAsset_isAllocated), F(AAsset_getBuffer), F(AAsset_openFileDescriptor64), F(AAsset_openFileDescriptor),
    F(AAssetManager_openDir), F(AAssetDir_getNextFileName), F(AAssetDir_rewind), F(AAssetDir_close),
    F(AConfiguration_new), F(AConfiguration_delete), F(AConfiguration_fromAssetManager),
    F(AConfiguration_getLanguage), F(AConfiguration_getCountry), F(AConfiguration_getDensity),
    F(AConfiguration_getOrientation), F(AConfiguration_getSdkVersion), F(AConfiguration_getScreenSize),
    F(AConfiguration_getTouchscreen), F(AConfiguration_getKeyboard), F(AConfiguration_getNavigation),
    F(AConfiguration_getUiModeType),
    F(ANativeActivity_setWindowFlags), F(ANativeActivity_setWindowFormat), F(ANativeActivity_finish),
    F(ANativeActivity_showSoftInput), F(ANativeActivity_hideSoftInput),
    F(AssetPackManager_init), F(AssetPackManager_destroy), F(AssetPackManager_onPause), F(AssetPackManager_onResume),
    F(AssetPackManager_requestDownload), F(AssetPackManager_cancelDownload), F(AssetPackManager_requestRemoval),
    F(AssetPackManager_getDownloadState), F(AssetPackDownloadState_getStatus),
    F(AssetPackDownloadState_getBytesDownloaded), F(AssetPackDownloadState_getTotalBytesToDownload),
    F(AssetPackDownloadState_destroy), F(AssetPackManager_getAssetPackLocation),
    F(AssetPackLocation_getStorageMethod), F(AssetPackLocation_getAssetsPath), F(AssetPackLocation_destroy),
    F(AssetPackManager_getShowConfirmationDialogStatus), F(AssetPackManager_showConfirmationDialog),
    F(slCreateEngine),
    { "SL_IID_ENGINE", (uintptr_t)&sl_iid_engine }, { "SL_IID_BUFFERQUEUE", (uintptr_t)&sl_iid_bufferqueue },
    { "SL_IID_PLAY", (uintptr_t)&sl_iid_play },
    { NULL, 0 }
};
