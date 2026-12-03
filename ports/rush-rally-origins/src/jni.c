/*
 * jni.c -- JavaVM/JNIEnv falsos para o Rush Rally Origins.
 *
 * Não existe Java: objetos são JObj (classe, string ou array). Métodos são
 * respondidos pelo nome; o que não é conhecido devolve zero/NULL e é registrado
 * no log (uma vez por método) para orientar o próximo ajuste.
 * Loja, conquistas, login, anúncios: sempre "indisponível" (nada é simulado).
 */
#define _GNU_SOURCE
#include "jni.h"

#include <pthread.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "ndk.h"

#define LOG(...) fprintf(stderr, "[jni] " __VA_ARGS__)

typedef union {
  uint8_t z; int8_t b; uint16_t c; int16_t s; int32_t i; int64_t j; float f; double d; void *l;
} jvalue;

enum { K_OBJ, K_CLASS, K_STRING, K_ARRAY };
typedef struct JObj {
  uint32_t magic;
  int kind;
  char *cls;      /* nome da classe (para K_CLASS: a própria) */
  char *str;      /* K_STRING (UTF-8) */
  int len, elsz;  /* K_ARRAY */
  void *data;
} JObj;
#define JMAGIC 0x4a4f424au

typedef struct { char *cls, *name, *sig; int is_static; } JMember;

static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static const char *g_pkg = "brownmonster.app.game.rushrallyremastered";
static char g_datadir[1024] = "./save";
/* pedido de texto pendente (RuAppHelpers.OpenUpSimpleTextInput) */
static int g_text_pending, g_text_id;
static char g_text_default[256];
static void (*g_text_recv)(void *, void *, int32_t, void *);
static void (*g_text_cancel)(void *, void *, int32_t);

static JObj *new_obj(int kind, const char *cls) {
  JObj *o = calloc(1, sizeof *o);
  o->magic = JMAGIC;
  o->kind = kind;
  o->cls = strdup(cls ? cls : "java/lang/Object");
  return o;
}
static JObj *new_str(const char *s) {
  JObj *o = new_obj(K_STRING, "java/lang/String");
  o->str = strdup(s ? s : "");
  return o;
}
static JObj *as_obj(void *p) {
  JObj *o = p;
  return (o && o->magic == JMAGIC) ? o : NULL;
}
static const char *str_of(void *p) {
  JObj *o = as_obj(p);
  return (o && o->kind == K_STRING) ? o->str : NULL;
}

/* classes: uma instância por nome (ponteiros estáveis) */
static JObj *g_classes[512];
static int g_nclasses;
static JObj *find_class(const char *name) {
  pthread_mutex_lock(&g_lock);
  for (int i = 0; i < g_nclasses; i++)
    if (!strcmp(g_classes[i]->cls, name)) { pthread_mutex_unlock(&g_lock); return g_classes[i]; }
  JObj *c = new_obj(K_CLASS, name);
  if (g_nclasses < 512) g_classes[g_nclasses++] = c;
  pthread_mutex_unlock(&g_lock);
  return c;
}

/* membros: um por (classe, nome, assinatura) */
static JMember *g_members[4096];
static int g_nmembers;
static JMember *get_member(void *cls, const char *name, const char *sig, int st) {
  JObj *c = as_obj(cls);
  const char *cn = c ? c->cls : "?";
  pthread_mutex_lock(&g_lock);
  for (int i = 0; i < g_nmembers; i++) {
    JMember *m = g_members[i];
    if (m->is_static == st && !strcmp(m->name, name) && !strcmp(m->sig, sig) && !strcmp(m->cls, cn)) {
      pthread_mutex_unlock(&g_lock);
      return m;
    }
  }
  JMember *m = calloc(1, sizeof *m);
  m->cls = strdup(cn);
  m->name = strdup(name);
  m->sig = strdup(sig);
  m->is_static = st;
  if (g_nmembers < 4096) g_members[g_nmembers++] = m;
  pthread_mutex_unlock(&g_lock);
  return m;
}

/* ------------------------------------------------- leitura de argumentos */
static const char *skip_type(const char *s) {
  while (*s == '[') s++;
  if (*s == 'L') { while (*s && *s != ';') s++; }
  return *s ? s + 1 : s;
}
static int read_args(const char *sig, va_list ap, jvalue *out, int max) {
  int n = 0;
  const char *s = sig + 1;
  while (*s && *s != ')' && n < max) {
    switch (*s) {
    case 'Z': case 'B': case 'C': case 'S': case 'I': out[n].j = 0; out[n].i = va_arg(ap, int); break;
    case 'J': out[n].j = va_arg(ap, int64_t); break;
    case 'F': out[n].f = (float)va_arg(ap, double); break;
    case 'D': out[n].d = va_arg(ap, double); break;
    default: out[n].l = va_arg(ap, void *); break;
    }
    n++;
    s = skip_type(s);
  }
  return n;
}
static char ret_type(const char *sig) {
  const char *r = strchr(sig, ')');
  return r ? r[1] : 'V';
}

/* -------------------------------------------------------------- despacho */
static int screen_w(void) { return ndk_screen_w(); }
static int screen_h(void) { return ndk_screen_h(); }

static void log_once(const char *what, JMember *m) {
  static JMember *seen[2048];
  static int nseen;
  pthread_mutex_lock(&g_lock);
  for (int i = 0; i < nseen; i++) if (seen[i] == m) { pthread_mutex_unlock(&g_lock); return; }
  if (nseen < 2048) seen[nseen++] = m;
  pthread_mutex_unlock(&g_lock);
  LOG("%s %s.%s%s\n", what, m->cls, m->name, m->sig);
}

static jvalue invoke(void *self, JMember *m, const jvalue *a) {
  jvalue r;
  r.j = 0;
  const char *n = m->name;
  char rt = ret_type(m->sig);
  int is_str = strstr(m->sig, ")Ljava/lang/String;") != NULL;

  if (!strcmp(n, "getPackageName")) { r.l = new_str(g_pkg); return r; }
  if (!strcmp(n, "getLanguage")) { r.l = new_str("en"); return r; }
  if (!strcmp(n, "getCountry")) { r.l = new_str("US"); return r; }
  if (!strcmp(n, "getClassLoader")) { r.l = new_obj(K_OBJ, "java/lang/ClassLoader"); return r; }
  if (!strcmp(n, "loadClass") || !strcmp(n, "forName")) {
    char buf[512];
    const char *cn = str_of(a[0].l);
    snprintf(buf, sizeof buf, "%s", cn ? cn : "?");
    for (char *p = buf; *p; p++) if (*p == '.') *p = '/';
    LOG("loadClass(%s)\n", buf);
    r.l = find_class(buf);
    return r;
  }
  /* SDK do jogo (brownmonster.rusdk): fatos do aparelho */
  if (!strcmp(n, "UpdateGamepadsAvailable")) { r.i = 1; return r; } /* controle embutido */
  /* RuInputGamepad: um único controle, deviceId 1 (o mesmo dos eventos de entrada) */
  if (!strcmp(n, "AssignUnusedDevice")) {
    static int assigned;
    r.i = assigned ? -1 : 1;
    LOG("AssignUnusedDevice(%d) -> %d\n", a[0].i, r.i);
    assigned = 1;
    return r;
  }
  if (!strcmp(n, "GetDeviceExists")) { r.z = a[0].i == 1; return r; }
  if (!strcmp(n, "GetDeviceName")) { r.l = new_str("RG43H Gamepad"); return r; }
  if (!strcmp(n, "GetDeviceCanVibrate")) { r.z = 0; return r; }
  if (!strcmp(n, "GetAxisMins") || !strcmp(n, "GetAxisMaxes")) {
    /* mesma ordem de GetAxisIndices: X Y Z RZ HAT_X HAT_Y LTRIG RTRIG GAS BRAKE */
    static const float mins[] = {-1, -1, -1, -1, -1, -1, 0, 0, 0, 0};
    static const float maxs[] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    JObj *o = new_obj(K_ARRAY, "[F");
    o->len = 10;
    o->elsz = 4;
    o->data = malloc(sizeof mins);
    memcpy(o->data, !strcmp(n, "GetAxisMins") ? mins : maxs, sizeof mins);
    r.l = o;
    return r;
  }
  if (!strcmp(n, "GetAxisIndices")) {
    static const int32_t axes[] = {0, 1, 11, 14, 15, 16, 17, 18, 22, 23};
    JObj *o = new_obj(K_ARRAY, "[I");
    o->len = sizeof axes / sizeof axes[0];
    o->elsz = 4;
    o->data = malloc(sizeof axes);
    memcpy(o->data, axes, sizeof axes);
    r.l = o;
    return r;
  }
  if (!strcmp(n, "GetDeviceTotalMemoryMB")) {
    r.f = (float)((double)sysconf(_SC_PHYS_PAGES) * sysconf(_SC_PAGESIZE) / (1024.0 * 1024.0));
    return r;
  }
  /* teclado do Android: sem teclado na tela, responde depois (no looper) como "cancelado" */
  if (!strcmp(n, "OpenUpSimpleTextInput")) {
    for (int k = 1; k <= 5; k++) LOG("OpenUpSimpleTextInput arg%d = \"%s\"\n", k, str_of(a[k].l) ? str_of(a[k].l) : "(null)");
    LOG("OpenUpSimpleTextInput id=%d flag=%d\n", a[6].i, a[7].z);
    pthread_mutex_lock(&g_lock);
    g_text_pending = 1;
    g_text_id = a[6].i;
    snprintf(g_text_default, sizeof g_text_default, "%s", str_of(a[3].l) ? str_of(a[3].l) : "");
    pthread_mutex_unlock(&g_lock);
    return r;
  }
  if (!strcmp(n, "GetUDID")) { r.l = new_str("rushrally-handheld"); return r; }
  if (!strcmp(n, "getRotation")) { r.i = 0; return r; }
  if (!strcmp(n, "getRefreshRate")) { r.f = 60.f; return r; }
  if (!strcmp(n, "getAbsolutePath") || !strcmp(n, "getPath")) { r.l = new_str(g_datadir); return r; }
  if (!strcmp(n, "getName") && is_str) {
    JObj *o = as_obj(self);
    r.l = new_str(o ? o->cls : "");
    return r;
  }
  if (!strcmp(n, "toString") && is_str) { r.l = new_str(""); return r; }

  /* objetos "de sistema" que o jogo só usa para chamar outros métodos */
  if (rt == 'L' && !is_str) {
    const char *s = strchr(m->sig, ')') + 2;
    char cls[256];
    size_t k = 0;
    while (s[k] && s[k] != ';' && k < sizeof cls - 1) { cls[k] = s[k]; k++; }
    cls[k] = 0;
    if (!strcmp(n, "getWindowManager") || !strcmp(n, "getDefaultDisplay") ||
        !strcmp(n, "getDefault") || !strcmp(n, "getSystemService") ||
        !strcmp(n, "getFilesDir") || !strcmp(n, "getExternalFilesDir") ||
        !strcmp(n, "getCacheDir") || !strcmp(n, "getResources") ||
        !strcmp(n, "getDisplayMetrics") || !strcmp(n, "getApplicationContext") ||
        !strcmp(n, "getWindow") || !strcmp(n, "getConnectionInfo")) {
      r.l = new_obj(K_OBJ, cls);
      return r;
    }
  }
  log_once("método sem resposta (devolve 0/NULL):", m);
  return r;
}

/* --------------------------------------------------- funções do JNIEnv */
typedef void JNIEnv;
#define V va_list

static int32_t GetVersion(JNIEnv *e) { return 0x00010006; }
static void *FindClass(JNIEnv *e, const char *n) { return find_class(n); }
static void *GetSuperclass(JNIEnv *e, void *c) { return NULL; }
static uint8_t IsAssignableFrom(JNIEnv *e, void *a, void *b) { return a == b; }
static int32_t Throw(JNIEnv *e, void *t) { LOG("Throw\n"); return 0; }
static int32_t ThrowNew(JNIEnv *e, void *c, const char *m) { LOG("ThrowNew(%s)\n", m ? m : ""); return 0; }
static void *ExceptionOccurred(JNIEnv *e) { return NULL; }
static void ExceptionDescribe(JNIEnv *e) {}
static void ExceptionClear(JNIEnv *e) {}
static void FatalError(JNIEnv *e, const char *m) { LOG("FatalError: %s\n", m); abort(); }
static int32_t PushLocalFrame(JNIEnv *e, int32_t c) { return 0; }
static void *PopLocalFrame(JNIEnv *e, void *r) { return r; }
static void *NewRef(JNIEnv *e, void *o) { return o; }
static void DeleteRef(JNIEnv *e, void *o) {}
static uint8_t IsSameObject(JNIEnv *e, void *a, void *b) { return a == b; }
static int32_t EnsureLocalCapacity(JNIEnv *e, int32_t c) { return 0; }
static void *AllocObject(JNIEnv *e, void *c) { JObj *k = as_obj(c); return new_obj(K_OBJ, k ? k->cls : NULL); }
static void *NewObjectA(JNIEnv *e, void *c, JMember *m, const jvalue *a) {
  JObj *k = as_obj(c);
  LOG("NewObject %s%s\n", k ? k->cls : "?", m ? m->sig : "");
  return new_obj(K_OBJ, k ? k->cls : NULL);
}
static void *NewObjectV(JNIEnv *e, void *c, JMember *m, V ap) { return NewObjectA(e, c, m, NULL); }
static void *NewObject(JNIEnv *e, void *c, JMember *m, ...) { return NewObjectA(e, c, m, NULL); }
static void *GetObjectClass(JNIEnv *e, void *o) { JObj *x = as_obj(o); return find_class(x ? x->cls : "java/lang/Object"); }
static uint8_t IsInstanceOf(JNIEnv *e, void *o, void *c) {
  JObj *x = as_obj(o), *k = as_obj(c);
  return x && k && !strcmp(x->cls, k->cls);
}
static void *GetMethodID(JNIEnv *e, void *c, const char *n, const char *s) { return get_member(c, n, s, 0); }
static void *GetStaticMethodID(JNIEnv *e, void *c, const char *n, const char *s) { return get_member(c, n, s, 1); }
static void *GetFieldID(JNIEnv *e, void *c, const char *n, const char *s) { return get_member(c, n, s, 0); }
static void *GetStaticFieldID(JNIEnv *e, void *c, const char *n, const char *s) { return get_member(c, n, s, 1); }

/* chamadas: Call<T>Method, CallNonvirtual<T>Method, CallStatic<T>Method (+V, +A) */
#define CALLS(T, RT, F)                                                                     \
  static RT Call##T##MethodA(JNIEnv *e, void *o, JMember *m, const jvalue *a) {             \
    return (RT)invoke(o, m, a).F;                                                           \
  }                                                                                         \
  static RT Call##T##MethodV(JNIEnv *e, void *o, JMember *m, V ap) {                        \
    jvalue a[24];                                                                           \
    read_args(m->sig, ap, a, 24);                                                           \
    return (RT)invoke(o, m, a).F;                                                           \
  }                                                                                         \
  static RT Call##T##Method(JNIEnv *e, void *o, JMember *m, ...) {                          \
    va_list ap; va_start(ap, m); RT r = Call##T##MethodV(e, o, m, ap); va_end(ap); return r; \
  }                                                                                         \
  static RT CallNonvirtual##T##MethodA(JNIEnv *e, void *o, void *c, JMember *m, const jvalue *a) { \
    return (RT)invoke(o, m, a).F;                                                           \
  }                                                                                         \
  static RT CallNonvirtual##T##MethodV(JNIEnv *e, void *o, void *c, JMember *m, V ap) {     \
    return Call##T##MethodV(e, o, m, ap);                                                   \
  }                                                                                         \
  static RT CallNonvirtual##T##Method(JNIEnv *e, void *o, void *c, JMember *m, ...) {       \
    va_list ap; va_start(ap, m); RT r = Call##T##MethodV(e, o, m, ap); va_end(ap); return r; \
  }                                                                                         \
  static RT CallStatic##T##MethodA(JNIEnv *e, void *c, JMember *m, const jvalue *a) {       \
    return (RT)invoke(c, m, a).F;                                                           \
  }                                                                                         \
  static RT CallStatic##T##MethodV(JNIEnv *e, void *c, JMember *m, V ap) {                  \
    return Call##T##MethodV(e, c, m, ap);                                                   \
  }                                                                                         \
  static RT CallStatic##T##Method(JNIEnv *e, void *c, JMember *m, ...) {                    \
    va_list ap; va_start(ap, m); RT r = Call##T##MethodV(e, c, m, ap); va_end(ap); return r; \
  }
CALLS(Object, void *, l)
CALLS(Boolean, uint8_t, z)
CALLS(Byte, int8_t, b)
CALLS(Char, uint16_t, c)
CALLS(Short, int16_t, s)
CALLS(Int, int32_t, i)
CALLS(Long, int64_t, j)
CALLS(Float, float, f)
CALLS(Double, double, d)

static void CallVoidMethodA(JNIEnv *e, void *o, JMember *m, const jvalue *a) { invoke(o, m, a); }
static void CallVoidMethodV(JNIEnv *e, void *o, JMember *m, V ap) {
  jvalue a[24];
  read_args(m->sig, ap, a, 24);
  invoke(o, m, a);
}
static void CallVoidMethod(JNIEnv *e, void *o, JMember *m, ...) {
  va_list ap; va_start(ap, m); CallVoidMethodV(e, o, m, ap); va_end(ap);
}
static void CallNonvirtualVoidMethodA(JNIEnv *e, void *o, void *c, JMember *m, const jvalue *a) { invoke(o, m, a); }
static void CallNonvirtualVoidMethodV(JNIEnv *e, void *o, void *c, JMember *m, V ap) { CallVoidMethodV(e, o, m, ap); }
static void CallNonvirtualVoidMethod(JNIEnv *e, void *o, void *c, JMember *m, ...) {
  va_list ap; va_start(ap, m); CallVoidMethodV(e, o, m, ap); va_end(ap);
}
static void CallStaticVoidMethodA(JNIEnv *e, void *c, JMember *m, const jvalue *a) { invoke(c, m, a); }
static void CallStaticVoidMethodV(JNIEnv *e, void *c, JMember *m, V ap) { CallVoidMethodV(e, c, m, ap); }
static void CallStaticVoidMethod(JNIEnv *e, void *c, JMember *m, ...) {
  va_list ap; va_start(ap, m); CallVoidMethodV(e, c, m, ap); va_end(ap);
}

/* campos */
static jvalue field(JMember *f) {
  jvalue r;
  r.j = 0;
  const char *n = f->name;
  if (!strcmp(n, "widthPixels")) r.i = screen_w();
  else if (!strcmp(n, "heightPixels")) r.i = screen_h();
  else if (!strcmp(n, "densityDpi")) r.i = 240;
  else if (!strcmp(n, "density") || !strcmp(n, "scaledDensity")) r.f = 1.5f;
  else if (!strcmp(n, "xdpi") || !strcmp(n, "ydpi")) r.f = 320.f;
  else if (!strcmp(n, "SDK_INT")) r.i = 30;
  else if (!strcmp(n, "MODEL") || !strcmp(n, "DEVICE") || !strcmp(n, "PRODUCT"))
    r.l = new_str(getenv("RR_MODEL") ? getenv("RR_MODEL") : "Handheld");
  else if (!strcmp(n, "MANUFACTURER") || !strcmp(n, "BRAND")) r.l = new_str("Anbernic");
  else if (!strcmp(n, "RELEASE")) r.l = new_str("11");
  else log_once("campo sem valor (devolve 0/NULL):", f);
  return r;
}
#define FIELDS(T, RT, F)                                                                  \
  static RT Get##T##Field(JNIEnv *e, void *o, JMember *f) { return (RT)field(f).F; }      \
  static RT GetStatic##T##Field(JNIEnv *e, void *c, JMember *f) { return (RT)field(f).F; } \
  static void Set##T##Field(JNIEnv *e, void *o, JMember *f, RT v) {}                      \
  static void SetStatic##T##Field(JNIEnv *e, void *c, JMember *f, RT v) {}
FIELDS(Object, void *, l)
FIELDS(Boolean, uint8_t, z)
FIELDS(Byte, int8_t, b)
FIELDS(Char, uint16_t, c)
FIELDS(Short, int16_t, s)
FIELDS(Int, int32_t, i)
FIELDS(Long, int64_t, j)
FIELDS(Float, float, f)
FIELDS(Double, double, d)

/* strings */
static void *NewStringUTF(JNIEnv *e, const char *s) { return new_str(s); }
static int32_t GetStringUTFLength(JNIEnv *e, void *s) { const char *p = str_of(s); return p ? (int32_t)strlen(p) : 0; }
static const char *GetStringUTFChars(JNIEnv *e, void *s, uint8_t *copy) {
  if (copy) *copy = 0;
  const char *p = str_of(s);
  return p ? p : "";
}
static void ReleaseStringUTFChars(JNIEnv *e, void *s, const char *c) {}
static int utf8_to_16(const char *s, uint16_t *out) {
  int n = 0;
  const unsigned char *p = (const unsigned char *)s;
  while (*p) {
    uint32_t c = *p++;
    if (c >= 0xc0) {
      int k = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1;
      c &= 0x3f >> k;
      while (k-- && (*p & 0xc0) == 0x80) c = (c << 6) | (*p++ & 0x3f);
    }
    if (c >= 0x10000) {
      if (out) { out[n] = 0xd800 + ((c - 0x10000) >> 10); out[n + 1] = 0xdc00 + ((c - 0x10000) & 0x3ff); }
      n += 2;
    } else {
      if (out) out[n] = c;
      n++;
    }
  }
  return n;
}
static void *NewString(JNIEnv *e, const uint16_t *u, int32_t len) {
  char *b = malloc(len * 3 + 1), *p = b;
  for (int i = 0; i < len; i++) {
    uint32_t c = u[i];
    if (c < 0x80) *p++ = c;
    else if (c < 0x800) { *p++ = 0xc0 | (c >> 6); *p++ = 0x80 | (c & 0x3f); }
    else { *p++ = 0xe0 | (c >> 12); *p++ = 0x80 | ((c >> 6) & 0x3f); *p++ = 0x80 | (c & 0x3f); }
  }
  *p = 0;
  void *r = new_str(b);
  free(b);
  return r;
}
static int32_t GetStringLength(JNIEnv *e, void *s) { const char *p = str_of(s); return p ? utf8_to_16(p, NULL) : 0; }
static const uint16_t *GetStringChars(JNIEnv *e, void *s, uint8_t *copy) {
  const char *p = str_of(s);
  if (!p) p = "";
  uint16_t *u = calloc(utf8_to_16(p, NULL) + 1, 2);
  utf8_to_16(p, u);
  if (copy) *copy = 1;
  return u;
}
static void ReleaseStringChars(JNIEnv *e, void *s, const uint16_t *c) { free((void *)c); }
static void GetStringRegion(JNIEnv *e, void *s, int32_t st, int32_t len, uint16_t *buf) {
  const uint16_t *u = GetStringChars(e, s, NULL);
  memcpy(buf, u + st, len * 2);
  free((void *)u);
}
static void GetStringUTFRegion(JNIEnv *e, void *s, int32_t st, int32_t len, char *buf) {
  const char *p = str_of(s);
  if (!p) p = "";
  memcpy(buf, p + st, len);
  buf[len] = 0;
}

/* arrays */
static void *new_array(int32_t len, int elsz, const char *cls) {
  JObj *o = new_obj(K_ARRAY, cls);
  o->len = len;
  o->elsz = elsz;
  o->data = calloc(len ? len : 1, elsz);
  return o;
}
static int32_t GetArrayLength(JNIEnv *e, void *a) { JObj *o = as_obj(a); return o && o->kind == K_ARRAY ? o->len : 0; }
static void *NewObjectArray(JNIEnv *e, int32_t len, void *c, void *init) {
  JObj *o = new_array(len, sizeof(void *), "[Ljava/lang/Object;");
  for (int i = 0; i < len; i++) ((void **)o->data)[i] = init;
  return o;
}
static void *GetObjectArrayElement(JNIEnv *e, void *a, int32_t i) {
  JObj *o = as_obj(a);
  return (o && i >= 0 && i < o->len) ? ((void **)o->data)[i] : NULL;
}
static void SetObjectArrayElement(JNIEnv *e, void *a, int32_t i, void *v) {
  JObj *o = as_obj(a);
  if (o && i >= 0 && i < o->len) ((void **)o->data)[i] = v;
}
#define NEWARR(T, SZ) static void *New##T##Array(JNIEnv *e, int32_t len) { return new_array(len, SZ, "[" #T); }
NEWARR(Boolean, 1) NEWARR(Byte, 1) NEWARR(Char, 2) NEWARR(Short, 2)
NEWARR(Int, 4) NEWARR(Long, 8) NEWARR(Float, 4) NEWARR(Double, 8)
static void *GetArrayElements(JNIEnv *e, void *a, uint8_t *copy) {
  if (copy) *copy = 0;
  JObj *o = as_obj(a);
  return o ? o->data : NULL;
}
static void ReleaseArrayElements(JNIEnv *e, void *a, void *p, int32_t mode) {}
static void GetArrayRegion(JNIEnv *e, void *a, int32_t st, int32_t len, void *buf) {
  JObj *o = as_obj(a);
  if (o) memcpy(buf, (char *)o->data + st * o->elsz, (size_t)len * o->elsz);
}
static void SetArrayRegion(JNIEnv *e, void *a, int32_t st, int32_t len, const void *buf) {
  JObj *o = as_obj(a);
  if (o) memcpy((char *)o->data + st * o->elsz, buf, (size_t)len * o->elsz);
}

typedef struct { const char *name, *sig; void *fn; } JNINativeMethod;
static int32_t RegisterNatives(JNIEnv *e, void *c, const JNINativeMethod *m, int32_t n) {
  JObj *k = as_obj(c);
  for (int i = 0; i < n; i++) LOG("RegisterNatives %s.%s%s\n", k ? k->cls : "?", m[i].name, m[i].sig);
  return 0;
}
static int32_t UnregisterNatives(JNIEnv *e, void *c) { return 0; }
static int32_t MonitorEnter(JNIEnv *e, void *o) { return 0; }
static int32_t MonitorExit(JNIEnv *e, void *o) { return 0; }
static void *g_vm_ptr;
static int32_t GetJavaVM(JNIEnv *e, void **vm) { *vm = &g_vm_ptr; return 0; }
static const uint16_t *GetStringCritical(JNIEnv *e, void *s, uint8_t *c) { return GetStringChars(e, s, c); }
static void ReleaseStringCritical(JNIEnv *e, void *s, const uint16_t *c) { free((void *)c); }
static uint8_t ExceptionCheck(JNIEnv *e) { return 0; }
static void *NewDirectByteBuffer(JNIEnv *e, void *addr, int64_t cap) {
  JObj *o = new_obj(K_ARRAY, "java/nio/ByteBuffer");
  o->data = addr;
  o->len = (int)cap;
  o->elsz = 1;
  return o;
}
static void *GetDirectBufferAddress(JNIEnv *e, void *b) { JObj *o = as_obj(b); return o ? o->data : NULL; }
static int64_t GetDirectBufferCapacity(JNIEnv *e, void *b) { JObj *o = as_obj(b); return o ? o->len : -1; }
static int32_t GetObjectRefType(JNIEnv *e, void *o) { return 1; }
static void *FromReflected(JNIEnv *e, void *m) { return NULL; }
static void *ToReflected(JNIEnv *e, void *c, void *m, uint8_t s) { return NULL; }
static void *DefineClass(JNIEnv *e, const char *n, void *l, const void *b, int32_t len) { return NULL; }

static intptr_t unimpl(void) {
  LOG("função JNI não implementada chamada (ret %p)\n", __builtin_return_address(0));
  return 0;
}

static void *g_env_tab[233];
static void *g_env_ptr;
static void *g_vm_tab[8];

/* JavaVM */
static int32_t DestroyJavaVM(void *vm) { return 0; }
static int32_t AttachCurrentThread(void *vm, void **env, void *args) { *env = &g_env_ptr; return 0; }
static int32_t DetachCurrentThread(void *vm) { return 0; }
static int32_t GetEnv(void *vm, void **env, int32_t ver) { *env = &g_env_ptr; return 0; }

static JObj *g_activity;

void jni_init(void **vm, void **env, void **activity_obj, const char *datadir) {
  snprintf(g_datadir, sizeof g_datadir, "%s", datadir);
  for (int i = 0; i < 233; i++) g_env_tab[i] = (void *)unimpl;
  void **t = g_env_tab;
  t[4] = GetVersion; t[5] = DefineClass; t[6] = FindClass; t[7] = FromReflected; t[8] = FromReflected;
  t[9] = ToReflected; t[10] = GetSuperclass; t[11] = IsAssignableFrom; t[12] = ToReflected;
  t[13] = Throw; t[14] = ThrowNew; t[15] = ExceptionOccurred; t[16] = ExceptionDescribe;
  t[17] = ExceptionClear; t[18] = FatalError; t[19] = PushLocalFrame; t[20] = PopLocalFrame;
  t[21] = NewRef; t[22] = DeleteRef; t[23] = DeleteRef; t[24] = IsSameObject; t[25] = NewRef;
  t[26] = EnsureLocalCapacity; t[27] = AllocObject; t[28] = NewObject; t[29] = NewObjectV;
  t[30] = NewObjectA; t[31] = GetObjectClass; t[32] = IsInstanceOf; t[33] = GetMethodID;
#define SET3(i, T) t[i] = Call##T##Method; t[i + 1] = Call##T##MethodV; t[i + 2] = Call##T##MethodA;
  SET3(34, Object) SET3(37, Boolean) SET3(40, Byte) SET3(43, Char) SET3(46, Short)
  SET3(49, Int) SET3(52, Long) SET3(55, Float) SET3(58, Double) SET3(61, Void)
#define SETN(i, T) t[i] = CallNonvirtual##T##Method; t[i + 1] = CallNonvirtual##T##MethodV; t[i + 2] = CallNonvirtual##T##MethodA;
  SETN(64, Object) SETN(67, Boolean) SETN(70, Byte) SETN(73, Char) SETN(76, Short)
  SETN(79, Int) SETN(82, Long) SETN(85, Float) SETN(88, Double) SETN(91, Void)
  t[94] = GetFieldID;
  t[95] = GetObjectField; t[96] = GetBooleanField; t[97] = GetByteField; t[98] = GetCharField;
  t[99] = GetShortField; t[100] = GetIntField; t[101] = GetLongField; t[102] = GetFloatField;
  t[103] = GetDoubleField;
  t[104] = SetObjectField; t[105] = SetBooleanField; t[106] = SetByteField; t[107] = SetCharField;
  t[108] = SetShortField; t[109] = SetIntField; t[110] = SetLongField; t[111] = SetFloatField;
  t[112] = SetDoubleField;
  t[113] = GetStaticMethodID;
#define SETS(i, T) t[i] = CallStatic##T##Method; t[i + 1] = CallStatic##T##MethodV; t[i + 2] = CallStatic##T##MethodA;
  SETS(114, Object) SETS(117, Boolean) SETS(120, Byte) SETS(123, Char) SETS(126, Short)
  SETS(129, Int) SETS(132, Long) SETS(135, Float) SETS(138, Double) SETS(141, Void)
  t[144] = GetStaticFieldID;
  t[145] = GetStaticObjectField; t[146] = GetStaticBooleanField; t[147] = GetStaticByteField;
  t[148] = GetStaticCharField; t[149] = GetStaticShortField; t[150] = GetStaticIntField;
  t[151] = GetStaticLongField; t[152] = GetStaticFloatField; t[153] = GetStaticDoubleField;
  t[154] = SetStaticObjectField; t[155] = SetStaticBooleanField; t[156] = SetStaticByteField;
  t[157] = SetStaticCharField; t[158] = SetStaticShortField; t[159] = SetStaticIntField;
  t[160] = SetStaticLongField; t[161] = SetStaticFloatField; t[162] = SetStaticDoubleField;
  t[163] = NewString; t[164] = GetStringLength; t[165] = GetStringChars; t[166] = ReleaseStringChars;
  t[167] = NewStringUTF; t[168] = GetStringUTFLength; t[169] = GetStringUTFChars;
  t[170] = ReleaseStringUTFChars; t[171] = GetArrayLength; t[172] = NewObjectArray;
  t[173] = GetObjectArrayElement; t[174] = SetObjectArrayElement;
  t[175] = NewBooleanArray; t[176] = NewByteArray; t[177] = NewCharArray; t[178] = NewShortArray;
  t[179] = NewIntArray; t[180] = NewLongArray; t[181] = NewFloatArray; t[182] = NewDoubleArray;
  for (int i = 183; i <= 190; i++) t[i] = GetArrayElements;
  for (int i = 191; i <= 198; i++) t[i] = ReleaseArrayElements;
  for (int i = 199; i <= 206; i++) t[i] = GetArrayRegion;
  for (int i = 207; i <= 214; i++) t[i] = SetArrayRegion;
  t[215] = RegisterNatives; t[216] = UnregisterNatives; t[217] = MonitorEnter; t[218] = MonitorExit;
  t[219] = GetJavaVM; t[220] = GetStringRegion; t[221] = GetStringUTFRegion;
  t[222] = GetArrayElements; t[223] = ReleaseArrayElements; t[224] = GetStringCritical;
  t[225] = ReleaseStringCritical; t[226] = NewRef; t[227] = DeleteRef; t[228] = ExceptionCheck;
  t[229] = NewDirectByteBuffer; t[230] = GetDirectBufferAddress; t[231] = GetDirectBufferCapacity;
  t[232] = GetObjectRefType;
  g_env_ptr = g_env_tab;

  for (int i = 0; i < 8; i++) g_vm_tab[i] = (void *)unimpl;
  g_vm_tab[3] = DestroyJavaVM;
  g_vm_tab[4] = AttachCurrentThread;
  g_vm_tab[5] = DetachCurrentThread;
  g_vm_tab[6] = GetEnv;
  g_vm_tab[7] = AttachCurrentThread;
  g_vm_ptr = g_vm_tab;

  g_activity = new_obj(K_OBJ, "brownmonster/app/game/ruracinggame/RacingGameActivity");
  *vm = &g_vm_ptr;
  *env = &g_env_ptr;
  *activity_obj = g_activity;
}

/* JNIEnv para chamar natives Java_* do jogo diretamente, se preciso */
void *jni_env(void) { return &g_env_ptr; }
void *jni_new_string(const char *s) { return new_str(s); }

void jni_set_text_callbacks(void *recv, void *cancel) {
  g_text_recv = (void (*)(void *, void *, int32_t, void *))recv;
  g_text_cancel = (void (*)(void *, void *, int32_t))cancel;
}
/* chamado pelo ALooper na thread do jogo: entrega a resposta do teclado pendente */
void jni_pump(void) {
  if (!g_text_pending) return;
  pthread_mutex_lock(&g_lock);
  int id = g_text_id;
  char txt[256];
  snprintf(txt, sizeof txt, "%s", g_text_default);
  g_text_pending = 0;
  pthread_mutex_unlock(&g_lock);
  const char *mode = getenv("RR_TEXTINPUT");
  void *cls = find_class("brownmonster/rusdk/ruapp/RuAppHelpers");
  if (mode && !strcmp(mode, "default") && g_text_recv) {
    LOG("texto: onTextInputRecieved(%d, \"%s\")\n", id, txt);
    g_text_recv(&g_env_ptr, cls, id, new_str(txt));
  } else if (g_text_cancel) {
    LOG("texto: onTextInputCancelled(%d)\n", id);
    g_text_cancel(&g_env_ptr, cls, id);
  }
}
