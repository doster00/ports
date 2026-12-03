// dmlinux: a AudioUnit de saída do AudioToolbox (compat/AudioToolbox/AudioToolbox.h) sobre ALSA, no lugar de coreaudio_aaudio.c.
// Initialize abre o PCM (DM_ALSA_DEVICE, padrão "default") em S16 intercalado na taxa e nos canais do formato que o host pôs; Start cria
// uma thread que chama o render callback do host em blocos de um período e grava com snd_pcm_writei bloqueante (é o ALSA que dá o ritmo);
// Stop só retorna depois que a thread terminou (o hle_audio.c conta com isso para passar a fila ao "silent sink"). Underrun: snd_pcm_recover.
// A libasound é aberta por dlopen: o binário não depende dela, e sem ela a unidade não existe e o host segue mudo, como antes.
#include <AudioToolbox/AudioToolbox.h>
#include <dlfcn.h>
#include <stdatomic.h>
#include <time.h>
#include <sys/resource.h>
#include "dm.h"

typedef struct _snd_pcm snd_pcm_t;
typedef unsigned long snd_pcm_uframes_t; typedef long snd_pcm_sframes_t;
enum { SND_PCM_STREAM_PLAYBACK = 0, SND_PCM_FORMAT_S16_LE = 2, SND_PCM_ACCESS_RW_INTERLEAVED = 3 };
static struct {
    int (*open)(snd_pcm_t **, const char *, int, int);
    int (*set_params)(snd_pcm_t *, int, int, unsigned, unsigned, int, unsigned);
    int (*get_params)(snd_pcm_t *, snd_pcm_uframes_t *, snd_pcm_uframes_t *);
    snd_pcm_sframes_t (*writei)(snd_pcm_t *, const void *, snd_pcm_uframes_t);
    int (*recover)(snd_pcm_t *, int, int);
    int (*drop)(snd_pcm_t *); int (*prepare)(snd_pcm_t *); int (*close)(snd_pcm_t *);
    const char *(*strerror)(int);
} A;
static int alsa_load(void) {
    static int ok = -1; if (ok >= 0) return ok;
    void *l = dlopen("libasound.so.2", RTLD_NOW | RTLD_LOCAL); ok = 0;
    if (!l) { LOG("[RED] audio: sem libasound.so.2 (%s): jogo mudo", dlerror()); return 0; }
#define S(f, n) *(void **)&A.f = dlsym(l, n); if (!A.f) { LOG("[RED] audio: libasound sem %s", n); return 0; }
    S(open, "snd_pcm_open") S(set_params, "snd_pcm_set_params") S(get_params, "snd_pcm_get_params") S(writei, "snd_pcm_writei")
    S(recover, "snd_pcm_recover") S(drop, "snd_pcm_drop") S(prepare, "snd_pcm_prepare") S(close, "snd_pcm_close") S(strerror, "snd_strerror")
#undef S
    return ok = 1;
}

struct dm_au_component { int unused; };
struct dm_au {
    AudioStreamBasicDescription fmt; AURenderCallbackStruct cb;
    snd_pcm_t *pcm; snd_pcm_uframes_t period, buffer, quantum;   // quantum: o bloco do host, 5 ms
    pthread_mutex_t mu; pthread_t th; _Atomic int run; int running, id;
    _Atomic uint64_t xruns, frames;
};
static struct dm_au_component g_output;

AudioComponent AudioComponentFindNext(AudioComponent after, const AudioComponentDescription *d) {
    return !after && d->componentType == kAudioUnitType_Output && alsa_load() ? &g_output : NULL;
}
OSStatus AudioComponentInstanceNew(AudioComponent c, AudioComponentInstance *out) {
    if (c != &g_output) return -1;
    struct dm_au *au = calloc(1, sizeof *au); if (!au) return -1;
    static _Atomic int n; au->id = atomic_fetch_add(&n, 1);
    pthread_mutex_init(&au->mu, NULL); *out = au; return noErr;
}
static void render(struct dm_au *au, void *audio, UInt32 frames) {
    UInt32 bytes = frames * au->fmt.mBytesPerFrame;
    AudioBufferList bl = {1, {{au->fmt.mChannelsPerFrame, bytes, audio}}};
    AudioUnitRenderActionFlags fl = 0; AudioTimeStamp ts = {0};
    if (!au->cb.inputProc || au->cb.inputProc(au->cb.inputProcRefCon, &fl, &ts, 0, frames, &bl)) memset(audio, 0, bytes);
}
static void *play_main(void *p) {
    struct dm_au *au = p; pthread_setname_np(pthread_self(), "audio-alsa");
    setpriority(PRIO_PROCESS, (id_t)gettid(), -16);
    size_t fb = au->fmt.mBytesPerFrame; uint8_t *buf = malloc(au->quantum * fb); if (!buf) return NULL;
    double t0 = 0, tl = 0; uint64_t fl = 0, rns = 0, nr = 0;
    while (atomic_load(&au->run)) {
        struct timespec r0, r1; clock_gettime(CLOCK_MONOTONIC, &r0);
        // O host consome a fila só em quanta inteiros de 5 ms (240 quadros a 48 kHz, o buffer que pede ao Core Audio): um pedido de 1114 (o período do
        // plug do dArkOS) voltava com 4 quanta e 154 quadros de zeros, e o jogo andava a 960/1114 = 0,86 da velocidade. Então render e escrita em quanta,
        // independentes do período do ALSA (o writei bloqueante segue dando o ritmo)
        render(au, buf, (UInt32)au->quantum);
        clock_gettime(CLOCK_MONOTONIC, &r1); rns += (uint64_t)((r1.tv_sec - r0.tv_sec) * 1000000000ll + (r1.tv_nsec - r0.tv_nsec)); nr++;
        uint8_t *q = buf; snd_pcm_uframes_t left = au->quantum;
        while (left && atomic_load(&au->run)) {
            snd_pcm_sframes_t w = A.writei(au->pcm, q, left);
            if (w < 0) {
                atomic_fetch_add(&au->xruns, 1);
                if (!atomic_load(&au->run)) break;   // Stop: o snd_pcm_drop soltou o writei com erro, não é falha
                if (A.recover(au->pcm, (int)w, 1) < 0) { LOG("[RED] audio: ALSA %d: %s", au->id, A.strerror((int)w)); usleep(5000); }
                continue;
            }
            left -= (snd_pcm_uframes_t)w; q += (size_t)w * fb; atomic_fetch_add(&au->frames, (uint64_t)w);
        }
        struct timespec now; clock_gettime(CLOCK_MONOTONIC, &now); double tn = now.tv_sec + now.tv_nsec / 1e9;
        if (!t0) { t0 = tl = tn; }
        if (tn - tl >= 10) {   // a cada 10 s: quadros gravados por segundo de relógio, underruns, tempo de render por período
            uint64_t f = atomic_load(&au->frames);
            LOG("audio: ALSA %d: %.0f quadros/s gravados (esperado %.0f), %llu underruns, render médio %.3f ms por bloco de 5 ms", au->id, (f - fl) / (tn - tl),
                au->fmt.mSampleRate, (unsigned long long)atomic_load(&au->xruns), nr ? rns / nr / 1e6 : 0.0);
            tl = tn; fl = f; rns = 0; nr = 0;
        }
    }
    free(buf); return NULL;
}
static OSStatus open_pcm(struct dm_au *au) {
    const char *dev = getenv("DM_ALSA_DEVICE"); if (!dev || !*dev) dev = "default";
    int r = A.open(&au->pcm, dev, SND_PCM_STREAM_PLAYBACK, 0);
    if (r < 0) { LOG("[RED] audio: ALSA %s: %s", dev, A.strerror(r)); au->pcm = NULL; return r; }
    const char *e = getenv("DM_ALSA_LATENCY_MS"); unsigned lat = (e && atoi(e) > 0 ? (unsigned)atoi(e) : 40) * 1000;
    r = A.set_params(au->pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, au->fmt.mChannelsPerFrame, (unsigned)au->fmt.mSampleRate, 1, lat);
    if (r < 0) { LOG("[RED] audio: ALSA set_params: %s", A.strerror(r)); A.close(au->pcm); au->pcm = NULL; return r; }
    A.get_params(au->pcm, &au->buffer, &au->period);
    if (!au->period) au->period = (snd_pcm_uframes_t)(au->fmt.mSampleRate / 200);
    au->quantum = (snd_pcm_uframes_t)(au->fmt.mSampleRate / 200 + 0.5);
    LOG("audio: ALSA %d em %s: %.0f Hz, %u canais, período %lu quadros (%.1f ms), buffer %lu (%.1f ms)", au->id, dev, au->fmt.mSampleRate, au->fmt.mChannelsPerFrame,
        au->period, au->period * 1000.0 / au->fmt.mSampleRate, au->buffer, au->buffer * 1000.0 / au->fmt.mSampleRate);
    return noErr;
}
static void stop_thread(struct dm_au *au) {
    if (!au->running) return;
    atomic_store(&au->run, 0);
    if (au->pcm) A.drop(au->pcm);   // solta um writei bloqueado
    pthread_join(au->th, NULL); au->running = 0;
    if (au->pcm) A.prepare(au->pcm);
}
OSStatus AudioComponentInstanceDispose(AudioComponentInstance au) {
    if (!au) return noErr;
    pthread_mutex_lock(&au->mu); stop_thread(au); if (au->pcm) { A.close(au->pcm); au->pcm = NULL; } pthread_mutex_unlock(&au->mu);
    pthread_mutex_destroy(&au->mu); free(au); return noErr;
}
OSStatus AudioUnitSetProperty(AudioUnit au, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement el, const void *data, UInt32 size) {
    (void)scope; (void)el;
    if (id == kAudioUnitProperty_StreamFormat && size >= sizeof au->fmt) {
        const AudioStreamBasicDescription *f = data;
        if (f->mFormatID != kAudioFormatLinearPCM || f->mBitsPerChannel != 16 || !(f->mFormatFlags & kLinearPCMFormatFlagIsSignedInteger)) return -50;
        au->fmt = *f; return noErr;
    }
    if (id == kAudioUnitProperty_SetRenderCallback && size >= sizeof au->cb) { au->cb = *(const AURenderCallbackStruct *)data; return noErr; }
    return -10879;
}
OSStatus AudioUnitGetProperty(AudioUnit au, AudioUnitPropertyID id, AudioUnitScope scope, AudioUnitElement el, void *data, UInt32 *size) {
    (void)scope; (void)el;
    if (id == kAudioUnitProperty_StreamFormat && *size >= sizeof au->fmt) { *(AudioStreamBasicDescription *)data = au->fmt; *size = sizeof au->fmt; return noErr; }
    return -10879;
}
OSStatus AudioUnitAddPropertyListener(AudioUnit au, AudioUnitPropertyID id, AudioUnitPropertyListenerProc fn, void *ctx) { (void)au; (void)id; (void)fn; (void)ctx; return noErr; }
OSStatus AudioUnitRemovePropertyListenerWithUserData(AudioUnit au, AudioUnitPropertyID id, AudioUnitPropertyListenerProc fn, void *ctx) { (void)au; (void)id; (void)fn; (void)ctx; return noErr; }
OSStatus AudioUnitInitialize(AudioUnit au) {
    if (!au->fmt.mChannelsPerFrame || !au->fmt.mSampleRate) return -50;
    pthread_mutex_lock(&au->mu); OSStatus st = au->pcm ? noErr : open_pcm(au); pthread_mutex_unlock(&au->mu); return st;
}
OSStatus AudioUnitUninitialize(AudioUnit au) {
    pthread_mutex_lock(&au->mu); stop_thread(au); if (au->pcm) { A.close(au->pcm); au->pcm = NULL; } pthread_mutex_unlock(&au->mu); return noErr;
}
OSStatus AudioOutputUnitStart(AudioUnit au) {
    pthread_mutex_lock(&au->mu);
    OSStatus st = au->pcm ? noErr : open_pcm(au);
    if (!st && !au->running) {
        atomic_store(&au->run, 1);
        if (pthread_create(&au->th, NULL, play_main, au)) { atomic_store(&au->run, 0); st = -1; } else au->running = 1;
    }
    pthread_mutex_unlock(&au->mu); return st;
}
OSStatus AudioOutputUnitStop(AudioUnit au) { pthread_mutex_lock(&au->mu); stop_thread(au); pthread_mutex_unlock(&au->mu); return noErr; }
