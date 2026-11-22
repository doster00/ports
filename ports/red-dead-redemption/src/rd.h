#pragma once
// rdloader: what is new for Red Dead Redemption (NativeActivity) on top of the Hades loader pieces
#include <stdint.h>

struct rd_config {
    char lang[3] = "en", country[3] = "US";   // AConfiguration (rd.cfg lang=pt country=BR)
    int density = 320;                         // AConfiguration_getDensity
};
extern rd_config rd_cfg;

enum { RD_SDK = 33, RD_DEVICE_ID = 5,
       RD_SOURCE_GAMEPAD = 0x00000401,          // AINPUT_SOURCE_GAMEPAD (keys)
       RD_SOURCE_JOYSTICK = 0x01000010 };       // AINPUT_SOURCE_JOYSTICK (axes)

struct AInputQueue;
struct AAssetManager;
AInputQueue *rd_input_queue(void);              // android_na.cpp
AAssetManager *rd_asset_manager(void);
bool rd_assets_load(const char *idx);
void rd_push_key(int android_keycode, bool down);
void rd_push_axes(const float *axes48);          // AMotionEvent axes, indexed by AMOTION_EVENT_AXIS_*
void rd_request_quit(void);                      // rd_main.cpp
