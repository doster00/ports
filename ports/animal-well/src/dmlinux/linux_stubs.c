// dmlinux: o que o host do DroidPlay Core pega do Android e ainda não existe no Linux.
// Primeiro marco (dmhost sem janela): sem saída de áudio, sem vídeos, driver Vulkan do sistema.
// Cada substituto avisa no log uma vez; nenhum finge sucesso.
#include "dm.h"
#include <AudioToolbox/AudioToolbox.h>
#include <stdio.h>
#include <stdlib.h>
#include <vulkan/vulkan.h>
#include "hle_movie_avc.h"
#include "hle_movie_av1.h"

static void once(int *flag, const char *what) { if (!*flag) { *flag = 1; fprintf(stderr, "[dmlinux] %s\n", what); } }

#ifndef DM_AUDIO_ALSA   // com DM_AUDIO_ALSA a AudioUnit vem de coreaudio_alsa.c
// ---- AudioToolbox (no Android: coreaudio_aaudio.c). Sem componente: hle_audio.c abre o áudio com -1 e segue mudo.
static int g_au_warn;
AudioComponent AudioComponentFindNext(AudioComponent after, const AudioComponentDescription *d) {
    (void)after; (void)d; once(&g_au_warn, "áudio: sem saída ainda (AudioUnit sobre ALSA a fazer)"); return NULL; }
OSStatus AudioComponentInstanceNew(AudioComponent c, AudioComponentInstance *out) { (void)c; if (out) *out = NULL; return -1; }
OSStatus AudioComponentInstanceDispose(AudioComponentInstance au) { (void)au; return 0; }
OSStatus AudioUnitSetProperty(AudioUnit au, AudioUnitPropertyID id, AudioUnitScope s, AudioUnitElement e, const void *d, UInt32 n) {
    (void)au; (void)id; (void)s; (void)e; (void)d; (void)n; return -1; }
OSStatus AudioUnitGetProperty(AudioUnit au, AudioUnitPropertyID id, AudioUnitScope s, AudioUnitElement e, void *d, UInt32 *n) {
    (void)au; (void)id; (void)s; (void)e; (void)d; (void)n; return -1; }
OSStatus AudioUnitAddPropertyListener(AudioUnit au, AudioUnitPropertyID id, AudioUnitPropertyListenerProc fn, void *ctx) {
    (void)au; (void)id; (void)fn; (void)ctx; return -1; }
OSStatus AudioUnitRemovePropertyListenerWithUserData(AudioUnit au, AudioUnitPropertyID id, AudioUnitPropertyListenerProc fn, void *ctx) {
    (void)au; (void)id; (void)fn; (void)ctx; return 0; }
OSStatus AudioUnitInitialize(AudioUnit au) { (void)au; return -1; }
OSStatus AudioUnitUninitialize(AudioUnit au) { (void)au; return 0; }
OSStatus AudioOutputUnitStart(AudioUnit au) { (void)au; return -1; }
OSStatus AudioOutputUnitStop(AudioUnit au) { (void)au; return 0; }
#endif
// AAC dos vídeos: como no Android, AudioConverterNew falha e o vídeo toca mudo
OSStatus AudioConverterNew(const AudioStreamBasicDescription *in, const AudioStreamBasicDescription *out, AudioConverterRef *c) {
    (void)in; (void)out; if (c) *c = NULL; return -1; }
OSStatus AudioConverterSetProperty(AudioConverterRef c, AudioConverterPropertyID id, UInt32 n, const void *d) { (void)c; (void)id; (void)n; (void)d; return -1; }
OSStatus AudioConverterFillComplexBuffer(AudioConverterRef c, AudioConverterComplexInputDataProc fn, void *ctx, UInt32 *p, AudioBufferList *o,
                                         AudioStreamPacketDescription *d) { (void)c; (void)fn; (void)ctx; (void)o; (void)d; if (p) *p = 0; return -1; }
OSStatus AudioConverterDispose(AudioConverterRef c) { (void)c; return 0; }

// ---- Vídeos H.264 / AV1 (no Android: media_android.c / av1_android.c). Quem chama não testa NULL: objeto vazio que recusa decodificar.
struct mavc { int dummy; };
struct mav1 { int dummy; };
static int g_mv_warn;
mavc *mavc_new(void) { once(&g_mv_warn, "vídeo: decodificador ausente, vídeos do jogo ficam sem imagem"); return calloc(1, sizeof(mavc)); }
void mavc_free(mavc *a) { free(a); }
void mavc_param_sets(mavc *a, const uint8_t *p, size_t n) { (void)a; (void)p; (void)n; }
void mavc_avcc(mavc *a, const uint8_t *p, size_t n) { (void)a; (void)p; (void)n; }
int mavc_decode(mavc *a, const uint8_t *p, int n, int64_t pts) { (void)a; (void)p; (void)n; (void)pts; return -1; }
int mavc_take(mavc *a, int flush, uint8_t *nv12, int w, int h, int64_t *pts) { (void)a; (void)flush; (void)nv12; (void)w; (void)h; (void)pts; return 0; }
int mavc_queued(const mavc *a) { (void)a; return 0; }
void mavc_set_rgba(mavc *a) { (void)a; }
void mavc_drop(mavc *a) { (void)a; }
int mavc_bt709(const mavc *a, int h) { (void)a; return h >= 720; }   // como o original sem SPS: BT.709 de 720 linhas para cima
mav1 *mav1_new(void) { once(&g_mv_warn, "vídeo: decodificador ausente, vídeos do jogo ficam sem imagem"); return calloc(1, sizeof(mav1)); }
void mav1_free(mav1 *a) { free(a); }
void mav1_reset(mav1 *a) { (void)a; }
int mav1_decode(mav1 *a, const uint8_t *d, size_t n, mav1_picture *out) { (void)a; (void)d; (void)n; (void)out; return -1; }
const char *mav1_backend(const mav1 *a) { (void)a; return "none"; }

#ifndef DM_GFX_VK   // no build com gfx_vk.c, o vk_driver.c fornece estas
// ---- Driver Vulkan (no Android: vk_driver.c, que troca o driver por adrenotools)
const char *vk_driver_name(void) { return NULL; }
const char *vk_result_str(VkResult r) {
    switch (r) {
    case VK_SUCCESS: return "VK_SUCCESS";
    case VK_ERROR_OUT_OF_HOST_MEMORY: return "VK_ERROR_OUT_OF_HOST_MEMORY";
    case VK_ERROR_OUT_OF_DEVICE_MEMORY: return "VK_ERROR_OUT_OF_DEVICE_MEMORY";
    case VK_ERROR_INITIALIZATION_FAILED: return "VK_ERROR_INITIALIZATION_FAILED";
    case VK_ERROR_DEVICE_LOST: return "VK_ERROR_DEVICE_LOST";
    case VK_ERROR_EXTENSION_NOT_PRESENT: return "VK_ERROR_EXTENSION_NOT_PRESENT";
    case VK_ERROR_FEATURE_NOT_PRESENT: return "VK_ERROR_FEATURE_NOT_PRESENT";
    case VK_ERROR_INCOMPATIBLE_DRIVER: return "VK_ERROR_INCOMPATIBLE_DRIVER";
    default: { static __thread char b[24]; snprintf(b, sizeof b, "VkResult %d", (int)r); return b; }
    }
}
#endif
