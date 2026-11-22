// Android NDK pieces (from Hades; the NativeActivity ones for RDR are in android_na.cpp):
// ANativeWindow_* (3), __android_log_write, __system_property_get, android_set_abort_message and
// AAudio (~25, played through SDL audio).
#include <SDL2/SDL.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

#include "platform.h"
#include "so_util.h"
#include "hd.h"

// ------------------------------------------------------------------ log
static ABI_ATTR int android_log_print(int prio, const char *tag, const char *fmt, ...)
{
    if (prio < hd_cfg.log_min_prio) return 0;
    va_list ap;
    va_start(ap, fmt);
    char line[2048];
    int n = vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    int len = n < 0 ? 0 : (n < (int)sizeof line ? n : (int)sizeof line - 1);
    bool has_nl = len > 0 && line[len - 1] == '\n';
    // one write per message, to the saved stderr (not fd 2: the guest may have piped it)
    fprintf(HD_OUT, "[%s/%d] %s%s", tag ? tag : "?", prio, line, has_nl ? "" : "\n");
    return n;
}

// ------------------------------------------------------------------ ANativeWindow
// The game gets this from ANativeWindow_fromSurface and hands it to eglCreateWindowSurface,
// which vk_bridge.cpp answers with SDL's own Vulkan surface: only the size matters here.
struct FakeNativeWindow { uint32_t magic; };
static FakeNativeWindow g_window = { 0x48444e57 /* 'HDNW' */ };

static ABI_ATTR void *ANativeWindow_fromSurface(void *env, void *surface) { (void)env; (void)surface; return &g_window; }
void *hd_native_window(void) { return &g_window; }   // rd_main.cpp: onNativeWindowCreated
static ABI_ATTR void ANativeWindow_acquire(void *w) { (void)w; }
static ABI_ATTR void ANativeWindow_release(void *w) { (void)w; }
static ABI_ATTR int32_t ANativeWindow_getWidth(void *w) { (void)w; int x, y; hd_drawable_size(&x, &y); static int said; if (said++ < 2) HD_LOG("ANativeWindow_getWidth -> %d", x); return x; }
static ABI_ATTR int32_t ANativeWindow_getHeight(void *w) { (void)w; int x, y; hd_drawable_size(&x, &y); static int said; if (said++ < 2) HD_LOG("ANativeWindow_getHeight -> %d", y); return y; }
static ABI_ATTR int32_t ANativeWindow_setBuffersGeometry(void *w, int32_t width, int32_t height, int32_t fmt)
{
    (void)w;
    HD_LOG("ANativeWindow_setBuffersGeometry(%d, %d, fmt %d) - ignored, SDL owns the surface", width, height, fmt);
    return 0;
}

// ------------------------------------------------------------------ AAudio over SDL audio
enum { AAUDIO_OK = 0, AAUDIO_ERROR_INTERNAL = -896 };
enum { AAUDIO_FORMAT_PCM_I16 = 1, AAUDIO_FORMAT_PCM_FLOAT = 2 };
enum { AAUDIO_CALLBACK_RESULT_CONTINUE = 0, AAUDIO_CALLBACK_RESULT_STOP = 1 };

struct AAudioStream;
typedef int32_t (*aaudio_data_cb)(AAudioStream *, void *user, void *audio, int32_t frames);
typedef void (*aaudio_error_cb)(AAudioStream *, void *user, int32_t error);

struct AAudioStreamBuilder {
    int32_t rate = 48000, channels = 2, format = AAUDIO_FORMAT_PCM_FLOAT, capacity = 0;
    aaudio_data_cb data_cb = nullptr; void *data_user = nullptr;
    aaudio_error_cb err_cb = nullptr; void *err_user = nullptr;
};

struct AAudioStream {
    AAudioStreamBuilder b;
    SDL_AudioDeviceID dev = 0;
    SDL_AudioSpec have = {};
    int32_t buffer_frames = 0;
    bool stopped = false;
    int64_t written = 0;   // frames handed to SDL (Oboe asks for it: latency, timestamps)
};

extern "C" void so_tls_init_thread(void);   // so_util.cpp
static void sdl_audio_cb(void *user, Uint8 *out, int len)
{
    // SDL's audio thread runs the game's callback: it needs the guests' thread-local data like any of theirs
    static thread_local bool tls_ready;
    if (!tls_ready) { so_tls_init_thread(); tls_ready = true; }
    AAudioStream *s = (AAudioStream *)user;
    int frame_bytes = s->have.channels * (s->b.format == AAUDIO_FORMAT_PCM_I16 ? 2 : 4);
    if (s->stopped || !s->b.data_cb) { memset(out, 0, len); return; }
    if (s->b.data_cb(s, s->b.data_user, out, len / frame_bytes) == AAUDIO_CALLBACK_RESULT_STOP)
        s->stopped = true;
    __atomic_fetch_add(&s->written, len / frame_bytes, __ATOMIC_RELAXED);
}

// ---- more of AAudio, for librdr.so's Oboe (looked up with dlsym; Hades did not use these)
static ABI_ATTR void AAudioStreamBuilder_setFramesPerDataCallback(AAudioStreamBuilder *, int32_t) {}
static ABI_ATTR void AAudioStreamBuilder_setDeviceId(AAudioStreamBuilder *, int32_t) {}
static ABI_ATTR void AAudioStreamBuilder_setSamplesPerFrame(AAudioStreamBuilder *b, int32_t v) { if (v > 0) b->channels = v; }
static ABI_ATTR void AAudioStreamBuilder_setSessionId(AAudioStreamBuilder *, int32_t) {}
static ABI_ATTR void AAudioStreamBuilder_setInputPreset(AAudioStreamBuilder *, int32_t) {}
static ABI_ATTR void AAudioStreamBuilder_setAllowedCapturePolicy(AAudioStreamBuilder *, int32_t) {}
static ABI_ATTR void AAudioStreamBuilder_setPrivacySensitive(AAudioStreamBuilder *, bool) {}
static ABI_ATTR void AAudioStreamBuilder_setPackageName(AAudioStreamBuilder *, const char *) {}
static ABI_ATTR void AAudioStreamBuilder_setAttributionTag(AAudioStreamBuilder *, const char *) {}
static ABI_ATTR void AAudioStreamBuilder_setChannelMask(AAudioStreamBuilder *, uint32_t) {}
static ABI_ATTR void AAudioStreamBuilder_setSpatializationBehavior(AAudioStreamBuilder *, int32_t) {}
static ABI_ATTR void AAudioStreamBuilder_setIsContentSpatialized(AAudioStreamBuilder *, bool) {}
static ABI_ATTR int64_t AAudioStream_getFramesWritten(AAudioStream *s) { return __atomic_load_n(&s->written, __ATOMIC_RELAXED); }
static ABI_ATTR int64_t AAudioStream_getFramesRead(AAudioStream *s) { return __atomic_load_n(&s->written, __ATOMIC_RELAXED); }
static ABI_ATTR int32_t AAudioStream_getTimestamp(AAudioStream *, int32_t, int64_t *, int64_t *) { return -889; /* AAUDIO_ERROR_UNIMPLEMENTED */ }
static ABI_ATTR int32_t AAudioStream_getSamplesPerFrame(AAudioStream *s) { return s->have.channels; }
static ABI_ATTR int32_t AAudioStream_getFramesPerDataCallback(AAudioStream *) { return 0; }
static ABI_ATTR int32_t AAudioStream_getPerformanceMode(AAudioStream *) { return 10; /* NONE */ }
static ABI_ATTR int32_t AAudioStream_getSharingMode(AAudioStream *) { return 1; /* SHARED */ }
static ABI_ATTR int32_t AAudioStream_getDeviceId(AAudioStream *) { return 0; }
static ABI_ATTR int32_t AAudioStream_getSessionId(AAudioStream *) { return -1; }
static ABI_ATTR int32_t AAudioStream_getDirection(AAudioStream *) { return 0; /* OUTPUT */ }
static ABI_ATTR int32_t AAudioStream_getUsage(AAudioStream *) { return 14; /* GAME */ }
static ABI_ATTR int32_t AAudioStream_getContentType(AAudioStream *) { return 2; /* MUSIC */ }
static ABI_ATTR int32_t AAudioStream_getInputPreset(AAudioStream *) { return 0; }
static ABI_ATTR int32_t AAudioStream_getAllowedCapturePolicy(AAudioStream *) { return 1; }
static ABI_ATTR uint32_t AAudioStream_getChannelMask(AAudioStream *) { return 0; }
static ABI_ATTR bool AAudioStream_isMMapUsed(AAudioStream *) { return false; }
static ABI_ATTR bool AAudioStream_isPrivacySensitive(AAudioStream *) { return false; }

static ABI_ATTR int32_t AAudio_createStreamBuilder(AAudioStreamBuilder **out) { *out = new AAudioStreamBuilder(); return AAUDIO_OK; }
static ABI_ATTR int32_t AAudioStreamBuilder_delete(AAudioStreamBuilder *b) { delete b; return AAUDIO_OK; }
static ABI_ATTR void AAudioStreamBuilder_setSampleRate(AAudioStreamBuilder *b, int32_t v) { if (v > 0) b->rate = v; }
static ABI_ATTR void AAudioStreamBuilder_setChannelCount(AAudioStreamBuilder *b, int32_t v) { if (v > 0) b->channels = v; }
static ABI_ATTR void AAudioStreamBuilder_setFormat(AAudioStreamBuilder *b, int32_t v) { if (v > 0) b->format = v; }
static ABI_ATTR void AAudioStreamBuilder_setBufferCapacityInFrames(AAudioStreamBuilder *b, int32_t v) { b->capacity = v; }
static ABI_ATTR void AAudioStreamBuilder_setDataCallback(AAudioStreamBuilder *b, aaudio_data_cb cb, void *u) { b->data_cb = cb; b->data_user = u; }
static ABI_ATTR void AAudioStreamBuilder_setErrorCallback(AAudioStreamBuilder *b, aaudio_error_cb cb, void *u) { b->err_cb = cb; b->err_user = u; }
static ABI_ATTR void AAudioStreamBuilder_setDirection(AAudioStreamBuilder *, int32_t) {}
static ABI_ATTR void AAudioStreamBuilder_setPerformanceMode(AAudioStreamBuilder *, int32_t) {}
static ABI_ATTR void AAudioStreamBuilder_setUsage(AAudioStreamBuilder *, int32_t) {}
static ABI_ATTR void AAudioStreamBuilder_setContentType(AAudioStreamBuilder *, int32_t) {}

static ABI_ATTR int32_t AAudioStreamBuilder_openStream(AAudioStreamBuilder *b, AAudioStream **out)
{
    AAudioStream *s = new AAudioStream();
    s->b = *b;
    SDL_AudioSpec want = {};
    want.freq = b->rate;
    want.channels = (Uint8)b->channels;
    want.format = (b->format == AAUDIO_FORMAT_PCM_I16) ? AUDIO_S16SYS : AUDIO_F32SYS;
    want.samples = (Uint16)hd_cfg.audio_samples;
    // with a data callback SDL pulls from it; without one the game pushes with AAudioStream_write (queue)
    want.callback = b->data_cb ? sdl_audio_cb : NULL;
    want.userdata = s;
    // No changes allowed: the game's callback writes exactly the format it asked for.
    s->dev = SDL_OpenAudioDevice(NULL, 0, &want, &s->have, 0);
    if (!s->dev) {
        HD_LOG("AAudio: SDL_OpenAudioDevice failed: %s", SDL_GetError());
        delete s;
        return AAUDIO_ERROR_INTERNAL;
    }
    s->buffer_frames = s->have.samples * 2;
    HD_LOG("AAudio: stream %d Hz, %d ch, %s, %d frames per burst", s->have.freq, s->have.channels,
           b->format == AAUDIO_FORMAT_PCM_I16 ? "s16" : "f32", s->have.samples);
    *out = s;
    return AAUDIO_OK;
}

static ABI_ATTR int32_t AAudioStream_requestStart(AAudioStream *s) { s->stopped = false; SDL_PauseAudioDevice(s->dev, 0); return AAUDIO_OK; }
static ABI_ATTR int32_t AAudioStream_requestPause(AAudioStream *s) { SDL_PauseAudioDevice(s->dev, 1); return AAUDIO_OK; }
static ABI_ATTR int32_t AAudioStream_requestStop(AAudioStream *s) { SDL_PauseAudioDevice(s->dev, 1); return AAUDIO_OK; }
static ABI_ATTR int32_t AAudioStream_close(AAudioStream *s) { SDL_CloseAudioDevice(s->dev); delete s; return AAUDIO_OK; }
static ABI_ATTR int32_t AAudioStream_getSampleRate(AAudioStream *s) { return s->have.freq; }
static ABI_ATTR int32_t AAudioStream_getChannelCount(AAudioStream *s) { return s->have.channels; }
static ABI_ATTR int32_t AAudioStream_getFormat(AAudioStream *s) { return s->b.format; }
static ABI_ATTR int32_t AAudioStream_getFramesPerBurst(AAudioStream *s) { return s->have.samples; }
static ABI_ATTR int32_t AAudioStream_getBufferSizeInFrames(AAudioStream *s) { return s->buffer_frames; }
static ABI_ATTR int32_t AAudioStream_getBufferCapacityInFrames(AAudioStream *s) { return s->have.samples * 4; }
static ABI_ATTR int32_t AAudioStream_setBufferSizeInFrames(AAudioStream *s, int32_t n) { s->buffer_frames = n; return n; }
static ABI_ATTR const char *AAudio_convertResultToText(int32_t r) { return r == AAUDIO_OK ? "AAUDIO_OK" : "AAUDIO_ERROR"; }
// blocking write (a stream opened without a data callback): into SDL's queue, waiting while more than
// about two buffers are queued; returns the frames taken
static ABI_ATTR int32_t AAudioStream_write(AAudioStream *s, const void *buf, int32_t frames, int64_t timeout_ns)
{
    if (!s || s->b.data_cb) return AAUDIO_ERROR_INTERNAL;
    int frame_bytes = s->have.channels * (s->b.format == AAUDIO_FORMAT_PCM_I16 ? 2 : 4);
    Uint32 limit = (Uint32)(s->buffer_frames > 0 ? s->buffer_frames : s->have.samples * 2) * frame_bytes;
    Uint32 t0 = SDL_GetTicks(), wait_ms = timeout_ns > 0 ? (Uint32)(timeout_ns / 1000000) : 0;
    while (SDL_GetQueuedAudioSize(s->dev) > limit) {
        if (SDL_GetTicks() - t0 >= wait_ms) return 0;
        SDL_Delay(1);
    }
    SDL_QueueAudio(s->dev, buf, (Uint32)frames * frame_bytes);
    __atomic_fetch_add(&s->written, frames, __ATOMIC_RELAXED);
    return frames;
}
static ABI_ATTR int32_t AAudioStream_read(AAudioStream *, void *, int32_t, int64_t) { return AAUDIO_ERROR_INTERNAL; }   // no input
static ABI_ATTR int32_t AAudioStream_release(AAudioStream *) { return AAUDIO_OK; }
static ABI_ATTR int32_t AAudio_setMMapPolicy(int32_t) { return AAUDIO_OK; }
static ABI_ATTR int32_t AAudio_getMMapPolicy(void) { return 1; /* NEVER */ }


// ------------------------------------------------------------------ the rest of what Hades imports
static ABI_ATTR int android_log_write(int prio, const char *tag, const char *text)
{
    if (prio < hd_cfg.log_min_prio) return 0;
    fprintf(HD_OUT, "[%s/%d] %s\n", tag ? tag : "?", prio, text ? text : "");
    return 0;
}
static ABI_ATTR int system_property_get(const char *name, char *value)
{
    // a few of Android's properties, matching ANativeActivity.sdkVersion (33): librdr.so's Oboe picks AAudio
    // only on API 27+ by ro.build.version.sdk (empty read as 0 -> OpenSL, which is not here). Others: empty.
    static const struct { const char *k, *v; } props[] = {
        { "ro.build.version.sdk", "33" }, { "ro.build.version.release", "13" },
        { "ro.product.manufacturer", "Anbernic" }, { "ro.product.model", "Handheld" },
        { "ro.product.brand", "linux" }, { "ro.product.device", "handheld" },
        { "ro.hardware", "rk3562" }, { "ro.board.platform", "rk3562" }, { "ro.product.cpu.abi", "arm64-v8a" },
    };
    if (!value) return 0;
    for (auto &p : props)
        if (name && !strcmp(name, p.k)) { strcpy(value, p.v); return (int)strlen(p.v); }
    static int said; if (name && said++ < 24) HD_LOG("property %s: empty", name);
    value[0] = 0; return 0;
}
static ABI_ATTR void android_set_abort_message(const char *msg) { HD_LOG("abort message: %s", msg ? msg : "(null)"); }

enum { AAUDIO_STREAM_STATE_STARTED = 4 };
static ABI_ATTR void AAudioStreamBuilder_setSharingMode(AAudioStreamBuilder *, int32_t) {}
static ABI_ATTR int32_t AAudioStream_getState(AAudioStream *s) { (void)s; return AAUDIO_STREAM_STATE_STARTED; }
static ABI_ATTR int32_t AAudioStream_getXRunCount(AAudioStream *) { return 0; }
static ABI_ATTR int32_t AAudioStream_requestFlush(AAudioStream *) { return AAUDIO_OK; }
static ABI_ATTR int32_t AAudioStream_waitForStateChange(AAudioStream *s, int32_t input, int32_t *next, int64_t timeout_ns)
{
    (void)s; (void)timeout_ns; if (next) *next = input; return AAUDIO_OK;
}
static ABI_ATTR const char *AAudio_convertStreamStateToText(int32_t st) { return st == AAUDIO_STREAM_STATE_STARTED ? "STARTED" : "OTHER"; }

#define F(name) { #name, (uintptr_t)&name }
DynLibFunction symtable_android[] = {
    { "__android_log_print", (uintptr_t)&android_log_print },
    { "__android_log_write", (uintptr_t)&android_log_write },
    { "__system_property_get", (uintptr_t)&system_property_get },
    { "android_set_abort_message", (uintptr_t)&android_set_abort_message },
    F(AAudioStreamBuilder_setSharingMode), F(AAudioStream_getState), F(AAudioStream_getXRunCount),
    F(AAudioStream_requestFlush), F(AAudioStream_waitForStateChange), F(AAudio_convertStreamStateToText),
    F(ANativeWindow_fromSurface), F(ANativeWindow_acquire), F(ANativeWindow_release),
    F(ANativeWindow_getWidth), F(ANativeWindow_getHeight), F(ANativeWindow_setBuffersGeometry),
    F(AAudio_createStreamBuilder), F(AAudioStreamBuilder_delete), F(AAudioStreamBuilder_setSampleRate),
    F(AAudioStreamBuilder_setChannelCount), F(AAudioStreamBuilder_setFormat),
    F(AAudioStreamBuilder_setBufferCapacityInFrames), F(AAudioStreamBuilder_setDataCallback),
    F(AAudioStreamBuilder_setErrorCallback), F(AAudioStreamBuilder_setDirection),
    F(AAudioStreamBuilder_setPerformanceMode), F(AAudioStreamBuilder_setUsage),
    F(AAudioStreamBuilder_setContentType), F(AAudioStreamBuilder_openStream),
    F(AAudioStream_requestStart), F(AAudioStream_requestPause), F(AAudioStream_requestStop),
    F(AAudioStream_close), F(AAudioStream_getSampleRate), F(AAudioStream_getChannelCount),
    F(AAudioStream_getFormat), F(AAudioStream_getFramesPerBurst), F(AAudioStream_getBufferSizeInFrames),
    F(AAudioStream_getBufferCapacityInFrames), F(AAudioStream_setBufferSizeInFrames),
    F(AAudio_convertResultToText),
    F(AAudioStreamBuilder_setFramesPerDataCallback), F(AAudioStreamBuilder_setDeviceId),
    F(AAudioStreamBuilder_setSamplesPerFrame), F(AAudioStreamBuilder_setSessionId),
    F(AAudioStreamBuilder_setInputPreset), F(AAudioStreamBuilder_setAllowedCapturePolicy),
    F(AAudioStreamBuilder_setPrivacySensitive), F(AAudioStreamBuilder_setPackageName),
    F(AAudioStreamBuilder_setAttributionTag), F(AAudioStreamBuilder_setChannelMask),
    F(AAudioStreamBuilder_setSpatializationBehavior), F(AAudioStreamBuilder_setIsContentSpatialized),
    F(AAudioStream_getFramesWritten), F(AAudioStream_getFramesRead), F(AAudioStream_getTimestamp),
    F(AAudioStream_getSamplesPerFrame), F(AAudioStream_getFramesPerDataCallback),
    F(AAudioStream_getPerformanceMode), F(AAudioStream_getSharingMode), F(AAudioStream_getDeviceId),
    F(AAudioStream_getSessionId), F(AAudioStream_getDirection), F(AAudioStream_getUsage),
    F(AAudioStream_getContentType), F(AAudioStream_getInputPreset), F(AAudioStream_getAllowedCapturePolicy),
    F(AAudioStream_getChannelMask), F(AAudioStream_isMMapUsed), F(AAudioStream_isPrivacySensitive),
    F(AAudioStream_write), F(AAudioStream_read), F(AAudioStream_release), F(AAudio_setMMapPolicy), F(AAudio_getMMapPolicy),
    { NULL, 0 }
};
