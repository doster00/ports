/* Tails of Iron (pmunity): stubs de hid.dll e setupapi.dll do Windows para o player Android.
 * HidLibrary (DS4/DualSense no PC) chama HidD_GetHidGuid e SetupDiGetClassDevs em
 * ControllerManagerBase.AutoDetectControllerType; sem as bibliotecas, o DllNotFoundException aborta o
 * BootStrapper (tela preta). Aqui: GUID zerado e INVALID_HANDLE_VALUE (-1) = nenhum dispositivo HID,
 * e HidDevices.EnumerateDevices devolve lista vazia, como num PC sem controle PlayStation.
 * Compilado duas vezes: -DHID -> libhid.so, -DSETUPAPI -> libsetupapi.so. */
#include <string.h>
#include <stdint.h>

#ifdef HID
void HidD_GetHidGuid(void *guid) { memset(guid, 0, 16); }
int HidD_GetAttributes(void *h, void *a) { (void)h; (void)a; return 0; }
#endif

#ifdef SETUPAPI
void *SetupDiGetClassDevs(void *g, const char *e, int w, int f) { (void)g; (void)e; (void)w; (void)f; return (void *)(intptr_t)-1; }
void *SetupDiGetClassDevsA(void *g, const char *e, int w, int f) { return SetupDiGetClassDevs(g, e, w, f); }
void *SetupDiGetClassDevsW(void *g, const char *e, int w, int f) { return SetupDiGetClassDevs(g, e, w, f); }
int SetupDiEnumDeviceInfo(void *s, int i, void *d) { (void)s; (void)i; (void)d; return 0; }
int SetupDiEnumDeviceInterfaces(void *s, void *d, void *g, int i, void *o) { (void)s; (void)d; (void)g; (void)i; (void)o; return 0; }
int SetupDiDestroyDeviceInfoList(void *s) { (void)s; return 1; }
int SetupDiCreateDeviceInfoList(void *g, int w) { (void)g; (void)w; return -1; }
#endif
