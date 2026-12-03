# fix3: Play Games v2 isAuthenticated/signIn -> Task bem-sucedida com AuthenticationResult.isAuthenticated()=false
# (GPGS -> SignInStatus.Canceled), em vez de Task falhada (-> InternalError, que o DREDGE transforma em excecao).
import sys
p = sys.argv[1]
t = open(p, encoding='utf-8').read()
def rep(old, new):
    global t
    assert t.count(old) == 1, old[:60]
    t = t.replace(old, new)
rep('H(rv_flow)    { return fj_l(failed_task((const char *)ud)); }\nH(task_ex)    { return fj_get_field(self, "ex", "Ljava/lang/Exception;"); }\n'
    '/* addOnCompleteListener(listener) / addOnFailureListener(listener): called at once (the task is done);\n   addOnSuccessListener: never. Each returns the task. */\n'
    'H(task_complete) { fj_call(a[0].l, "onComplete", (const char *)ud, self); return fj_l(self); }\n'
    'H(task_failure)  { fj_call(a[0].l, "onFailure", "(Ljava/lang/Exception;)V", fj_get_field(self, "ex", "Ljava/lang/Exception;").l); return fj_l(self); }\n'
    'H(task_complete2) { fj_call(a[1].l, "onComplete", (const char *)ud, self); return fj_l(self); }\n'
    'H(task_failure2)  { fj_call(a[1].l, "onFailure", "(Ljava/lang/Exception;)V", fj_get_field(self, "ex", "Ljava/lang/Exception;").l); return fj_l(self); }\n',
    '''H(rv_flow)    { return fj_l(failed_task((const char *)ud)); }
/* a task already done well: no exception, its result in "res" */
static jobject done_task(const char *cls, jobject res)
{
    jobject t = fj_new_by_name(cls, NULL, NULL);
    fj_set_obj(t, "res", "Ljava/lang/Object;", res);
    return t;
}
static jobject task_exception(jobject self) { return fj_get_field(self, "ex", "Ljava/lang/Exception;").l; }
H(task_ex)    { return fj_l(task_exception(self)); }
H(task_ok)    { return fj_z(task_exception(self) ? JNI_FALSE : JNI_TRUE); }
H(task_res)   { return task_exception(self) ? fj_l(NULL) : fj_get_field(self, "res", "Ljava/lang/Object;"); }
/* addOnCompleteListener(listener): called at once (the task is done); addOnFailureListener(listener): at once
   when the task failed, addOnSuccessListener(listener): at once with the result when it did not.
   Each returns the task. */
H(task_complete) { fj_call(a[0].l, "onComplete", (const char *)ud, self); return fj_l(self); }
H(task_failure)  { jobject ex = task_exception(self); if (ex) fj_call(a[0].l, "onFailure", "(Ljava/lang/Exception;)V", ex); return fj_l(self); }
H(task_success)  { if (!task_exception(self)) fj_call(a[0].l, "onSuccess", "(Ljava/lang/Object;)V", fj_get_field(self, "res", "Ljava/lang/Object;").l); return fj_l(self); }
H(task_complete2) { fj_call(a[1].l, "onComplete", (const char *)ud, self); return fj_l(self); }
H(task_failure2)  { jobject ex = task_exception(self); if (ex) fj_call(a[1].l, "onFailure", "(Ljava/lang/Exception;)V", ex); return fj_l(self); }
H(task_success2)  { if (!task_exception(self)) fj_call(a[1].l, "onSuccess", "(Ljava/lang/Object;)V", fj_get_field(self, "res", "Ljava/lang/Object;").l); return fj_l(self); }
''')
rep('H(pg_client) { up_log("Play Games: a sign-in client made: its sign-in fails"); return fj_l(fj_new_by_name(PG "/GamesSignInClient", NULL, NULL)); }',
    '''H(pg_client) { up_log("Play Games: a sign-in client made: no player is signed in"); return fj_l(fj_new_by_name(PG "/GamesSignInClient", NULL, NULL)); }
/* isAuthenticated / signIn: a task done well whose AuthenticationResult says no player is signed in, as on a
   phone with Play Games and no account in it (the plugin reports SignInStatus.Canceled). A failed task gave
   InternalError, which some games turn into an exception that stops their loading (DREDGE). */
H(pg_auth)   { return fj_l(done_task(GTASK, fj_new_by_name(PG "/AuthenticationResult", NULL, NULL))); }''')
rep('        M(T, "isSuccessful", "()Z", h_false);\n        M(T, "getResult", "()Ljava/lang/Object;", h_null);',
    '        M(T, "isSuccessful", "()Z", task_ok);\n        M(T, "getResult", "()Ljava/lang/Object;", task_res);')
rep('        snprintf(sig, sizeof sig, "(L%s/OnSuccessListener;)L%s;", P, T);\n        M(T, "addOnSuccessListener", sig, h_self);\n        snprintf(sig, sizeof sig, "(Landroid/app/Activity;L%s/OnSuccessListener;)L%s;", P, T);\n        M(T, "addOnSuccessListener", sig, h_self);',
    '        snprintf(sig, sizeof sig, "(L%s/OnSuccessListener;)L%s;", P, T);\n        M(T, "addOnSuccessListener", sig, task_success);\n        snprintf(sig, sizeof sig, "(Landroid/app/Activity;L%s/OnSuccessListener;)L%s;", P, T);\n        M(T, "addOnSuccessListener", sig, task_success2);')
rep('    MU(PG "/GamesSignInClient", "isAuthenticated", "()L" GTASK ";", rv_flow, GTASK);\n    MU(PG "/GamesSignInClient", "signIn", "()L" GTASK ";", rv_flow, GTASK);',
    '    CLS(PG "/AuthenticationResult", NULL);\n    M(PG "/AuthenticationResult", "isAuthenticated", "()Z", h_false);\n    M(PG "/GamesSignInClient", "isAuthenticated", "()L" GTASK ";", pg_auth);\n    M(PG "/GamesSignInClient", "signIn", "()L" GTASK ";", pg_auth);')
open(p, 'w', encoding='utf-8', newline='\n').write(t)
print("ok")
