/* Tails of Iron (pmunity, rota android): XInputInterface (XInputDotNetPure) para o player Android.
 *
 * O build de PC só reconhece controle por XInput (Xbox), HID (DS4/DualSense) ou HIDapi (Pro Controller);
 * sem a DLL, GamePad.GetState lança DllNotFoundException em ControllerManagerBase.AutoDetectControllerType
 * e o BootStrapper para (tela preta). Aqui o pad do console (evdev, /dev/input/event*) é entregue como um
 * controle Xbox no índice 0: o jogo entra no modo XboxPC e lê tudo por GamePad.GetState.
 *
 * Mapa = gamecontrollerdb do PortMaster (posição física, como o SDL): botão de baixo = A, direita = B,
 * esquerda = X, cima = Y. TL2/TR2 digitais viram gatilhos 0/255. Y dos eixos invertido (XInput: + = cima).
 * TI_XINPUT_SWAP=1 troca A<->B e X<->Y. TI_XINPUT_DEV=/dev/input/eventN força o dispositivo.
 */
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <linux/input.h>

#define XI_UP 0x0001
#define XI_DOWN 0x0002
#define XI_LEFT 0x0004
#define XI_RIGHT 0x0008
#define XI_START 0x0010
#define XI_BACK 0x0020
#define XI_LTHUMB 0x0040
#define XI_RTHUMB 0x0080
#define XI_LSHOULDER 0x0100
#define XI_RSHOULDER 0x0200
#define XI_GUIDE 0x0400
#define XI_A 0x1000
#define XI_B 0x2000
#define XI_X 0x4000
#define XI_Y 0x8000

struct raw_state {           /* XInputDotNetPure.GamePadState.RawState */
    uint32_t packet;
    uint16_t buttons;
    uint8_t lt, rt;
    int16_t lx, ly, rx, ry;
};

static int fd = -2;
static uint32_t packet;
static uint16_t buttons;
static uint8_t lt, rt;
static int16_t ax[4];        /* lx ly rx ry, já em XInput */
static int absmin[4] = {-1800, -1800, -1800, -1800}, absmax[4] = {1800, 1800, 1800, 1800};
static int swapab;

static int is_pad(int f) {
    unsigned long keys[(KEY_MAX + 1) / (8 * sizeof(long)) + 1];
    memset(keys, 0, sizeof keys);
    if (ioctl(f, EVIOCGBIT(EV_KEY, sizeof keys), keys) < 0) return 0;
    return (keys[BTN_SOUTH / (8 * sizeof(long))] >> (BTN_SOUTH % (8 * sizeof(long)))) & 1;
}

static void open_pad(void) {
    const char *forced = getenv("TI_XINPUT_DEV");
    char p[64];
    swapab = getenv("TI_XINPUT_SWAP") && atoi(getenv("TI_XINPUT_SWAP"));
    fd = -1;
    for (int i = 0; i < 32 && fd < 0; i++) {
        if (forced) { if (i) break; snprintf(p, sizeof p, "%s", forced); }
        else snprintf(p, sizeof p, "/dev/input/event%d", i);
        int f = open(p, O_RDONLY | O_NONBLOCK);
        if (f < 0) continue;
        if (forced || is_pad(f)) fd = f; else close(f);
    }
    if (fd < 0) { fprintf(stderr, "[xinputstub] no pad found\n"); return; }
    static const int codes[4] = {ABS_X, ABS_Y, ABS_RX, ABS_RY};
    for (int i = 0; i < 4; i++) {
        struct input_absinfo a;
        if (ioctl(fd, EVIOCGABS(codes[i]), &a) == 0 && a.maximum > a.minimum) { absmin[i] = a.minimum; absmax[i] = a.maximum; }
    }
    fprintf(stderr, "[xinputstub] pad %s fd %d\n", p, fd);
}

static int16_t scale(int i, int v, int invert) {
    long span = (long)absmax[i] - absmin[i];
    long c = ((long)v - absmin[i]) * 65535 / span - 32768;
    if (invert) c = -c - 1;
    if (c > 32767) c = 32767;
    if (c < -32768) c = -32768;
    return (int16_t)c;
}

static void setbit(uint16_t bit, int on) { if (on) buttons |= bit; else buttons &= (uint16_t)~bit; }

static void key(int code, int on) {
    switch (code) {
    case BTN_EAST:  setbit(swapab ? XI_B : XI_A, on); break;   /* b1 = a (baixo) */
    case BTN_SOUTH: setbit(swapab ? XI_A : XI_B, on); break;   /* b0 = b (direita) */
    case BTN_NORTH: setbit(swapab ? XI_Y : XI_X, on); break;   /* b2 = x (esquerda) */
    case BTN_WEST:  setbit(swapab ? XI_X : XI_Y, on); break;   /* b3 = y (cima) */
    case BTN_TL: setbit(XI_LSHOULDER, on); break;
    case BTN_TR: setbit(XI_RSHOULDER, on); break;
    case BTN_TL2: lt = on ? 255 : 0; break;
    case BTN_TR2: rt = on ? 255 : 0; break;
    case BTN_DPAD_UP: setbit(XI_UP, on); break;
    case BTN_DPAD_DOWN: setbit(XI_DOWN, on); break;
    case BTN_DPAD_LEFT: setbit(XI_LEFT, on); break;
    case BTN_DPAD_RIGHT: setbit(XI_RIGHT, on); break;
    case BTN_TRIGGER_HAPPY1: case BTN_SELECT: setbit(XI_BACK, on); break;
    case BTN_TRIGGER_HAPPY2: case BTN_START: setbit(XI_START, on); break;
    case BTN_TRIGGER_HAPPY3: case BTN_THUMBL: setbit(XI_LTHUMB, on); break;
    case BTN_TRIGGER_HAPPY4: case BTN_THUMBR: setbit(XI_RTHUMB, on); break;
    case BTN_TRIGGER_HAPPY5: case BTN_MODE: setbit(XI_GUIDE, on); break;
    default: return;
    }
    packet++;
}

static void pump(void) {
    struct input_event ev[64];
    for (;;) {
        ssize_t n = read(fd, ev, sizeof ev);
        if (n <= 0) break;
        for (int i = 0; i < (int)(n / sizeof ev[0]); i++) {
            if (ev[i].type == EV_KEY && ev[i].value != 2) key(ev[i].code, ev[i].value != 0);
            else if (ev[i].type == EV_ABS) {
                switch (ev[i].code) {
                case ABS_X:  ax[0] = scale(0, ev[i].value, 0); break;
                case ABS_Y:  ax[1] = scale(1, ev[i].value, 1); break;
                case ABS_RX: ax[2] = scale(2, ev[i].value, 0); break;
                case ABS_RY: ax[3] = scale(3, ev[i].value, 1); break;
                default: continue;
                }
                packet++;
            }
        }
    }
}

uint32_t XInputGamePadGetState(uint32_t index, struct raw_state *s) {
    if (fd == -2) open_pad();
    if (index != 0 || fd < 0) return 1167;   /* ERROR_DEVICE_NOT_CONNECTED */
    pump();
    s->packet = packet;
    s->buttons = buttons;
    s->lt = lt; s->rt = rt;
    s->lx = ax[0]; s->ly = ax[1]; s->rx = ax[2]; s->ry = ax[3];
    return 0;
}

void XInputGamePadSetState(uint32_t index, float left, float right) { (void)index; (void)left; (void)right; }
