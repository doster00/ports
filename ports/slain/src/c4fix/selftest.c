/* selftest: dlopen c4fix like box64 does and check what it hands out */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
typedef void (*fn)(void);
int main(int c, char **v) {
  void *h = dlopen(v[1], RTLD_LAZY | RTLD_GLOBAL); if (!h) { printf("dlopen: %s\n", dlerror()); return 1; }
  fn (*gpa)(const unsigned char *) = (fn (*)(const unsigned char *))dlsym(h, "glXGetProcAddressARB");
  printf("glDrawBuffer dlsym=%p gpa=%p\n", dlsym(h, "glDrawBuffer"), gpa ? (void *)gpa((const unsigned char *)"glDrawBuffer") : 0);
  printf("glClear dlsym=%p gpa=%p\n", dlsym(h, "glClear"), gpa ? (void *)gpa((const unsigned char *)"glClear") : 0);
  Dl_info i; if (dladdr(dlsym(h, "glClear"), &i)) printf("glClear from %s\n", i.dli_fname);
  if (dladdr(dlsym(h, "glDrawBuffer"), &i)) printf("glDrawBuffer from %s\n", i.dli_fname);
  if (dladdr((void *)gpa, &i)) printf("glXGetProcAddressARB from %s\n", i.dli_fname);
  return 0; }
