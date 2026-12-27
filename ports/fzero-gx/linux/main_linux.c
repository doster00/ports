/* Ponto de entrada Linux do F-Zero GX (camada própria sobre FZeroGX-nx/fzero-gx-decomp).
 * Uso: fzerogx <imagem.iso|pasta> [memcard.raw]
 * Lê a ISO do usuário; nenhum dado do jogo vem no pacote. */
#include <SDL2/SDL.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "ax_port.h"
#include "launch.h"
#include "log.h"
#include "pad_port.h"

bool fzlinux_quit_requested(void);
void fzlinux_request_quit(void);

bool fzgx_applet_running(void) { return !fzlinux_quit_requested(); }
void fzgx_minus_poll(bool down) { (void)down; }

/* ---- controle: SDL GameController + teclado, porta 1 ---- */
static SDL_GameController *g_pad;

static int16_t axis(SDL_GameControllerAxis a, bool invert)
{
    int v = g_pad ? SDL_GameControllerGetAxis(g_pad, a) : 0;
    if (invert) v = -v - 1;
    return (int16_t)(v < -32768 ? -32768 : v > 32767 ? 32767 : v);
}

static void pad_sample(fzgx_pad_input in[FZGX_PAD_PORTS])
{
    memset(in, 0, sizeof(fzgx_pad_input) * FZGX_PAD_PORTS);
    SDL_PumpEvents();
    SDL_Event e;
    while (SDL_PeepEvents(&e, 1, SDL_GETEVENT, SDL_QUIT, SDL_QUIT) > 0) fzlinux_request_quit();
    if (!g_pad)
        for (int i = 0; i < SDL_NumJoysticks(); i++)
            if (SDL_IsGameController(i) && (g_pad = SDL_GameControllerOpen(i))) break;
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    fzgx_pad_input *p = &in[0];
    p->connected = true;
    uint32_t b = 0;
#define BTN(cond, bit) if (cond) b |= bit
    BTN(k[SDL_SCANCODE_X] || k[SDL_SCANCODE_RETURN], FZGX_PAD_IN_A);
    BTN(k[SDL_SCANCODE_Z] || k[SDL_SCANCODE_BACKSPACE], FZGX_PAD_IN_B);
    BTN(k[SDL_SCANCODE_S], FZGX_PAD_IN_X);
    BTN(k[SDL_SCANCODE_A], FZGX_PAD_IN_Y);
    BTN(k[SDL_SCANCODE_SPACE], FZGX_PAD_IN_START);
    BTN(k[SDL_SCANCODE_C], FZGX_PAD_IN_Z);
    BTN(k[SDL_SCANCODE_Q], FZGX_PAD_IN_L);
    BTN(k[SDL_SCANCODE_W], FZGX_PAD_IN_R);
    BTN(k[SDL_SCANCODE_I], FZGX_PAD_IN_UP);
    BTN(k[SDL_SCANCODE_K], FZGX_PAD_IN_DOWN);
    BTN(k[SDL_SCANCODE_J], FZGX_PAD_IN_LEFT);
    BTN(k[SDL_SCANCODE_L], FZGX_PAD_IN_RIGHT);
    int sx = (k[SDL_SCANCODE_RIGHT] ? 32767 : 0) - (k[SDL_SCANCODE_LEFT] ? 32767 : 0);
    int sy = (k[SDL_SCANCODE_UP] ? 32767 : 0) - (k[SDL_SCANCODE_DOWN] ? 32767 : 0);
    if (k[SDL_SCANCODE_Q]) p->trigger_l = 255;
    if (k[SDL_SCANCODE_W]) p->trigger_r = 255;
    if (g_pad) {
#define GB(btn, bit) if (SDL_GameControllerGetButton(g_pad, btn)) b |= bit
        GB(SDL_CONTROLLER_BUTTON_A, FZGX_PAD_IN_A);
        GB(SDL_CONTROLLER_BUTTON_B, FZGX_PAD_IN_B);
        GB(SDL_CONTROLLER_BUTTON_X, FZGX_PAD_IN_X);
        GB(SDL_CONTROLLER_BUTTON_Y, FZGX_PAD_IN_Y);
        GB(SDL_CONTROLLER_BUTTON_START, FZGX_PAD_IN_START);
        GB(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, FZGX_PAD_IN_Z);
        GB(SDL_CONTROLLER_BUTTON_DPAD_UP, FZGX_PAD_IN_UP);
        GB(SDL_CONTROLLER_BUTTON_DPAD_DOWN, FZGX_PAD_IN_DOWN);
        GB(SDL_CONTROLLER_BUTTON_DPAD_LEFT, FZGX_PAD_IN_LEFT);
        GB(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, FZGX_PAD_IN_RIGHT);
        if (SDL_GameControllerGetButton(g_pad, SDL_CONTROLLER_BUTTON_BACK) &&
            SDL_GameControllerGetButton(g_pad, SDL_CONTROLLER_BUTTON_START)) fzlinux_request_quit();
        if (!sx) sx = axis(SDL_CONTROLLER_AXIS_LEFTX, false);
        if (!sy) sy = axis(SDL_CONTROLLER_AXIS_LEFTY, true);
        p->substick_x = axis(SDL_CONTROLLER_AXIS_RIGHTX, false);
        p->substick_y = axis(SDL_CONTROLLER_AXIS_RIGHTY, true);
        int tl = SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) >> 7;
        int tr = SDL_GameControllerGetAxis(g_pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) >> 7;
        if (tl > p->trigger_l) p->trigger_l = (uint8_t)tl;
        if (tr > p->trigger_r) p->trigger_r = (uint8_t)tr;
        if (p->trigger_l > 230) b |= FZGX_PAD_IN_L;
        if (p->trigger_r > 230) b |= FZGX_PAD_IN_R;
    }
    if (k[SDL_SCANCODE_ESCAPE]) fzlinux_request_quit();
    p->buttons = b;
    p->stick_x = (int16_t)sx;
    p->stick_y = (int16_t)sy;
}

/* ---- áudio: o ax_out.c (ramo host) entrega blocos 48 kHz estéreo ao sink ---- */
static SDL_AudioDeviceID g_audio;

static void audio_sink(const int16_t *stereo48k, unsigned frames, void *ctx)
{
    (void)ctx;
    if (!g_audio) { SDL_Delay(frames / 48); return; }
    /* a fila do SDL dita o ritmo, como o audout no Switch (no máximo ~60 ms) */
    while (SDL_GetQueuedAudioSize(g_audio) > 48000 * 4 * 60 / 1000) SDL_Delay(2);
    SDL_QueueAudio(g_audio, stereo48k, frames * 4);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "uso: %s <GFZE01.iso|pasta do disco> [memcard_a.raw]\n", argv[0]);
        return 2;
    }
    const char *logpath = getenv("FZ_LOG") ? getenv("FZ_LOG") : "fzerogx.log";
    fzgx_log_open(logpath);
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMECONTROLLER) != 0) {
        fzgx_log("linux: SDL_Init: %s", SDL_GetError());
        return 1;
    }
    static fzgx_launch L;
    struct stat st;
    if (stat(argv[1], &st) != 0) { fzgx_log("linux: %s não existe", argv[1]); return 1; }
    L.disc.kind = S_ISDIR(st.st_mode) ? FZGX_DISC_FOLDER : FZGX_DISC_IMAGE;
    snprintf(L.disc.path, sizeof L.disc.path, "%s", argv[1]);
    if (L.disc.kind == FZGX_DISC_IMAGE) {
        uint8_t boot[0x440];
        FILE *f = fopen(argv[1], "rb");
        size_t n = f ? fread(boot, 1, sizeof boot, f) : 0;
        if (f) fclose(f);
        if (!fzgx_parse_boot(boot, n, L.disc.game_id, &L.disc.revision)) {
            fzgx_log("linux: %s não é um disco suportado", argv[1]);
            return 1;
        }
    } else {
        snprintf(L.disc.game_id, sizeof L.disc.game_id, "GFZE01");
    }
    const char *aspect = getenv("FZ_ASPECT");
    L.aspect = aspect && !strcmp(aspect, "16:9") ? FZGX_ASPECT_16_9 : aspect && !strcmp(aspect, "stretch") ? FZGX_ASPECT_4_3_STRETCH : FZGX_ASPECT_4_3;
    L.refresh_hz = 60;
    snprintf(L.memcard_a, sizeof L.memcard_a, "%s", argc > 2 ? argv[2] : "memcard_a.raw");
    L.efb_scale = getenv("FZ_EFB") ? atoi(getenv("FZ_EFB")) : 1;
    L.audio = getenv("FZ_AUDIO") ? atoi(getenv("FZ_AUDIO")) : 1;
    L.frame_skip = getenv("FZ_SKIP") ? atoi(getenv("FZ_SKIP")) : 0;

    fzgx_pad_set_backend(pad_sample, NULL);
    if (L.audio) {
        SDL_AudioSpec want = {0}, have;
        want.freq = 48000; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 512;
        g_audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
        if (g_audio) SDL_PauseAudioDevice(g_audio, 0);
        else fzgx_log("linux: sem saída de áudio: %s", SDL_GetError());
        fzgx_ax_set_sink(audio_sink, NULL);
    }
    fzgx_log("linux: %s (%s) aspect %d efb %d audio %d", L.disc.path, L.disc.game_id, (int)L.aspect, L.efb_scale, L.audio);
    int rc = fzgx_game_run(&L);
    fzgx_log("linux: fzgx_game_run -> %d", rc);
    fzgx_log_close();
    SDL_Quit();
    return rc < 0 ? 1 : 0;
}
