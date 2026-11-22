// Android NDK pieces libhades.so imports (docs/imports.txt):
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
static ABI_ATTR void ANativeWindow_acquire(void *w) { (void)w; }
static ABI_ATTR void ANativeWindow_release(void *w) { (void)w; }
static ABI_ATTR int32_t ANativeWindow_getWidth(void *w) { (void)w; int x, y; hd_drawable_size(&x, &y); return x; }
static ABI_ATTR int32_t ANativeWindow_getHeight(void *w) { (void)w; int x, y; hd_drawable_size(&x, &y); return y; }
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
};

static void sdl_audio_cb(void *user, Uint8 *out, int len)
{
    AAudioStream *s = (AAudioStream *)user;
    int frame_bytes = s->have.channels * (s->b.format == AAUDIO_FORMAT_PCM_I16 ? 2 : 4);
    if (s->stopped || !s->b.data_cb) { memset(out, 0, len); return; }
    if (s->b.data_cb(s, s->b.data_user, out, len / frame_bytes) == AAUDIO_CALLBACK_RESULT_STOP)
        s->stopped = true;
}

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
    want.callback = sdl_audio_cb;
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


// ------------------------------------------------------------------ the rest of what Hades imports
static ABI_ATTR int android_log_write(int prio, const char *tag, const char *text)
{
    if (prio < hd_cfg.log_min_prio) return 0;
    fprintf(HD_OUT, "[%s/%d] %s\n", tag ? tag : "?", prio, text ? text : "");
    return 0;
}
static ABI_ATTR int system_property_get(const char *name, char *value)
{
    // no Android properties here: the guest sees them all empty
    (void)name; if (value) value[0] = 0; return 0;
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
    { NULL, 0 }
};
