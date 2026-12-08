#ifndef RR_JNI_H
#define RR_JNI_H
void jni_init(void **vm, void **env, void **activity_obj, const char *datadir);
void *jni_env(void);
void *jni_new_string(const char *s);
void jni_set_text_callbacks(void *recv, void *cancel);
void jni_pump(void);
#endif
