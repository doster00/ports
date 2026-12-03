/* ndk.h -- NDK falso (libandroid/liblog) sobre SDL2 */
#ifndef NDK_H
#define NDK_H

#include <stddef.h>
#include <stdint.h>

typedef struct ANativeActivityCallbacks {
  void (*onStart)(void *activity);
  void (*onResume)(void *activity);
  void *(*onSaveInstanceState)(void *activity, size_t *outSize);
  void (*onPause)(void *activity);
  void (*onStop)(void *activity);
  void (*onDestroy)(void *activity);
  void (*onWindowFocusChanged)(void *activity, int hasFocus);
  void (*onNativeWindowCreated)(void *activity, void *window);
  void (*onNativeWindowResized)(void *activity, void *window);
  void (*onNativeWindowRedrawNeeded)(void *activity, void *window);
  void (*onNativeWindowDestroyed)(void *activity, void *window);
  void (*onInputQueueCreated)(void *activity, void *queue);
  void (*onInputQueueDestroyed)(void *activity, void *queue);
  void (*onContentRectChanged)(void *activity, const void *rect);
  void (*onConfigurationChanged)(void *activity);
  void (*onLowMemory)(void *activity);
} ANativeActivityCallbacks;

typedef struct ANativeActivity {
  ANativeActivityCallbacks *callbacks;
  void *vm;
  void *env;
  void *clazz;
  const char *internalDataPath;
  const char *externalDataPath;
  int32_t sdkVersion;
  void *instance;
  void *assetManager;
  const char *obbPath;
} ANativeActivity;

/* tabela de símbolos libandroid/liblog que este módulo exporta para a .so */
void *ndk_resolve(const char *name);

/* SDL é iniciado sob demanda na thread do jogo */
void ndk_sdl_init(void);
int ndk_screen_w(void);
int ndk_screen_h(void);

/* objetos falsos entregues ao glue */
void *ndk_input_queue(void);
void *ndk_window(void);
void *ndk_asset_manager(void);

/* pedido de saída (SELECT+START ou SDL_QUIT) */
extern volatile int g_quit_requested;

#endif
