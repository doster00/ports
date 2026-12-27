"""Aplica UA_PAD_WINXINPUT=1 no runtime/host/input.c do pmunity (tag last-armhf). Uso: ua_host-winpad.py <input.c>
O jogo le Input.GetKey(JoystickButtonN)/eixos com a numeracao do Windows (XInput). O player Android numera diferente:
botoes L1 4, R1 5, L2 6, R2 7, L3 8, R3 9, Start 10, Select 11; eixos X, Y, Z, RZ, HAT_X, HAT_Y, LTRIGGER.
Com a opcao: Select -> botao 6, Start -> botao 7, gatilhos so no 3o eixo (LT negativo, RT positivo, como o perfil do jogo),
analogico direito nos eixos 4/5 e direcional nos 6/7 (cima positivo). Idempotente."""
import sys
p = sys.argv[1]; s = open(p, encoding="utf-8").read()
if "UA_PAD_WINXINPUT" in s: print("ja aplicado"); sys.exit()
def rep(a, b):
    global s
    assert s.count(a) == 1, (s.count(a), a)
    s = s.replace(a, b)
rep("static int keycode(int b)\n", '''// UA_PAD_WINXINPUT=1: the pad numbered as Unity's Windows player numbers an XInput pad, for a game that reads
// JoystickButton<n> and raw axes with its Windows numbers
static int win_pad(void)
{
    static int v = -1;
    if (v < 0) v = getenv("UA_PAD_WINXINPUT") && !strcmp(getenv("UA_PAD_WINXINPUT"), "1");
    return v;
}
static int out_key(int k)       // the key code Unity gets (its Android button 6 = L2, 7 = R2)
{
    if (!win_pad()) return k;
    if (k == UP_KEYCODE_BUTTON_SELECT) return UP_KEYCODE_BUTTON_L2;
    if (k == UP_KEYCODE_BUTTON_START) return UP_KEYCODE_BUTTON_R2;
    return k;
}
static int keycode(int b)
''')
rep("p->down ? UP_ACTION_DOWN : UP_ACTION_UP, p->key, 0, 0);", "p->down ? UP_ACTION_DOWN : UP_ACTION_UP, out_key(p->key), 0, 0);")
rep("down ? UP_ACTION_DOWN : UP_ACTION_UP, key, 0, 0);", "down ? UP_ACTION_DOWN : UP_ACTION_UP, out_key(key), 0, 0);")
rep("    ax[8] = UP_AXIS_BRAKE; val[8] = v[6];\n", '''    if (win_pad())
    {
        val[2] = v[7] - v[6]; val[3] = v[2]; val[4] = v[3];     // Z: triggers; RZ, HAT_X: right stick
        val[5] = v[4]; val[6] = -v[5]; val[7] = 0;              // HAT_Y, LTRIGGER: d-pad (up positive)
    }
    ax[8] = UP_AXIS_BRAKE; val[8] = v[6];
''')
rep("    if (l2 != p->l2) up_inject_key", "    if (win_pad()) return;\n    if (l2 != p->l2) up_inject_key")
# o eixo LTRIGGER passa a ir de -1 a 1
assert s.count("trig ? 0.f : -1.f") >= 1
s = s.replace("trig ? 0.f : -1.f", "trig && !win_pad() ? 0.f : -1.f")
open(p, "w", encoding="utf-8", newline="\n").write(s); print("aplicado")
