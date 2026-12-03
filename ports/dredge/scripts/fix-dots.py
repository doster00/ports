import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
old = """    snprintf(a, sizeof a, "%.*s", (int)strlen(sub) - 2, sub + 1);
    snprintf(b, sizeof b, "%.*s", (int)strlen(sup) - 2, sup + 1);
    fj_class *c = class_lookup_raw(a), *t = class_lookup_raw(b);"""
new = """    snprintf(a, sizeof a, "%.*s", (int)strlen(sub) - 2, sub + 1);
    snprintf(b, sizeof b, "%.*s", (int)strlen(sup) - 2, sup + 1);
    /* Unity's AndroidJNIHelper.GetSignature names an AndroidJavaObject argument by getClass().getName():
     * dots ("Lcom.unity3d.player.UnityPlayerActivity;"), which Java's ReflectionHelper accepts (dredge fix) */
    for (char *x = a; *x; x++) if (*x == '.') *x = '/';
    for (char *x = b; *x; x++) if (*x == '.') *x = '/';
    fj_class *c = class_lookup_raw(a), *t = class_lookup_raw(b);"""
assert s.count(old) == 1, 'trecho nao encontrado'
s = s.replace(old, new)
# o mesmo tipo escrito com pontos e com barras e "o mesmo": compara normalizado em type_fit
old2 = """static int type_fit(const char *m, const char *r, int param)
{
    if (!strcmp(m, r)) return 2;"""
new2 = """static int same_type(const char *m, const char *r)
{
    for (; *m && *r; m++, r++)
        if (*m != *r && !((*m == '.' || *m == '/') && (*r == '.' || *r == '/'))) return 0;
    return *m == *r;
}
static int type_fit(const char *m, const char *r, int param)
{
    if (same_type(m, r)) return 2;"""
assert s.count(old2) == 1, 'type_fit nao encontrado'
s = s.replace(old2, new2)
open(p, 'w', encoding='utf-8', newline='\n').write(s)
print('ok')
