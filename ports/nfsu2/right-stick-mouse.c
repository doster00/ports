#include <SDL2/SDL.h>
#include <dlfcn.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* This address belongs to the exact executable verified by NFSU2.sh. */
#define GUEST_POINTER_ADDRESS 0x47baa0
#define CURSOR_TIMEOUT_MS 8000

extern void *lookup_next(void *, const char *);
__asm__(".symver lookup_next,dlsym@GLIBC_2.17");

static int (*poll_event)(SDL_Event *);
static void (*const guest_pointer)(float, float, int) =
    (void (*)(float, float, int))(uintptr_t)GUEST_POINTER_ADDRESS;

static SDL_JoystickID controller = -1;
static Sint16 right_x, right_y;
static float x = 0.5f, y = 0.5f;
static Uint32 last_tick, last_use;
static bool select_held, clicked, active, trace;

__attribute__((constructor))
static void init(void)
{
    poll_event = (int (*)(SDL_Event *))lookup_next(RTLD_NEXT, "SDL_PollEvent");
    trace = getenv("NFSU2_POINTER_TRACE") != NULL;
}

static float velocity(Sint16 axis)
{
    const float deadzone = 6500.0f;
    const float magnitude = axis < 0 ? -(float)axis : (float)axis;
    if (magnitude <= deadzone)
        return 0.0f;
    const float position = (magnitude - deadzone) / (32768.0f - deadzone);
    const float speed = position * (0.2f + 0.8f * position);
    return axis < 0 ? -speed : speed;
}

static float clamp(float value)
{
    if (value < 0.0f)
        return 0.0f;
    return value > 1.0f ? 1.0f : value;
}

static void send_pointer(int phase)
{
    guest_pointer(x, y, phase);
    if (trace)
        fprintf(stderr, "[NFSU2 pointer] phase=%d x=%.3f y=%.3f\n", phase, x, y);
}

static void update_pointer(Uint32 now)
{
    Uint32 elapsed = now - last_tick;
    if (elapsed < 16)
        return;
    last_tick = now;
    const float dx = velocity(right_x);
    const float dy = velocity(right_y);
    if (dx != 0.0f || dy != 0.0f) {
        if (elapsed > 50)
            elapsed = 50;
        const float next_x = clamp(x + (float)elapsed * 0.00062f * dx);
        const float next_y = clamp(y + (float)elapsed * 0.00110f * dy);
        last_use = now;
        if (!active || next_x != x || next_y != y) {
            active = true;
            x = next_x;
            y = next_y;
            send_pointer(1);
        }
    } else if (active && !clicked && now - last_use >= CURSOR_TIMEOUT_MS) {
        active = false;
        guest_pointer(1.0f, 1.0f, 1);
    }
}

static void reset_controller(void)
{
    if (clicked)
        send_pointer(2);
    if (active)
        guest_pointer(1.0f, 1.0f, 1);
    controller = -1;
    select_held = clicked = active = false;
    right_x = right_y = 0;
}

static bool handle_event(const SDL_Event *event, Uint32 now)
{
    if (event->type == SDL_CONTROLLERDEVICEREMOVED && event->cdevice.which == controller)
        reset_controller();
    if (event->type == SDL_WINDOWEVENT && event->window.event == SDL_WINDOWEVENT_FOCUS_LOST)
        reset_controller();
    if (event->type == SDL_CONTROLLERAXISMOTION) {
        if (controller == -1)
            controller = event->caxis.which;
        if (event->caxis.which == controller) {
            if (event->caxis.axis == SDL_CONTROLLER_AXIS_RIGHTX)
                right_x = event->caxis.value;
            if (event->caxis.axis == SDL_CONTROLLER_AXIS_RIGHTY)
                right_y = event->caxis.value;
        }
    }
    if (event->type != SDL_CONTROLLERBUTTONDOWN && event->type != SDL_CONTROLLERBUTTONUP)
        return false;

    if (controller == -1)
        controller = event->cbutton.which;
    if (controller != event->cbutton.which)
        return false;
    const bool down = event->type == SDL_CONTROLLERBUTTONDOWN;
    if (event->cbutton.button == SDL_CONTROLLER_BUTTON_BACK)
        select_held = down;
    if (event->cbutton.button != SDL_CONTROLLER_BUTTON_RIGHTSTICK)
        return false;

    if (down ? (active && !select_held) : clicked) {
        clicked = down;
        last_use = now;
        send_pointer(down ? 0 : 2);
        return true;
    }
    return false;
}

int SDL_PollEvent(SDL_Event *event)
{
    int result;
    do {
        result = poll_event(event);
        if (!event)
            return result;
        const Uint32 now = SDL_GetTicks();
        update_pointer(now);
        if (!result || !handle_event(event, now))
            return result;
    } while (true);
}
