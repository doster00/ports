/* globaltest: what the global scope (RTLD_DEFAULT) hands out for glDrawBuffer */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
typedef void (*fn)(void);
int main(void) {
  fn (*gpa)(const unsigned char *) = (fn (*)(const unsigned char *))dlsym(RTLD_DEFAULT, "glXGetProcAddressARB");
  Dl_info i; void *p = gpa ? (void *)gpa((const unsigned char *)"glDrawBuffer") : 0;
  if (gpa && dladdr((void *)gpa, &i)) printf("glXGetProcAddressARB from %s\n", i.dli_fname);
  if (p && dladdr(p, &i)) printf("glDrawBuffer %p from %s sym %s\n", p, i.dli_fname, i.dli_sname ? i.dli_sname : "?");
  return 0; }
