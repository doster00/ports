import sys
p = sys.argv[1]
s = open(p, encoding='utf-8').read()
old_decl = "static unsigned s_back_mask, s_start_mask;      /* by controller index */\n"
new_decl = old_decl + '''/* apkport/RG52: RECOMP_OVERLAY_PAIR names the button held with Back to open the
 * overlay (an SDL name: start, leftshoulder, rightshoulder, leftstick, ...);
 * default start, as upstream. Lets Select+Start stay the firmware's quit. */
static int overlay_pair_button(void)
{
    static int b = -2;
    if (b == -2) {
        const char *e = getenv("RECOMP_OVERLAY_PAIR");
        b = SDL_CONTROLLER_BUTTON_START;
        if (e && *e) {
            int g = (int)SDL_GameControllerGetButtonFromString(e);
            if (g != SDL_CONTROLLER_BUTTON_INVALID) b = g;
        }
        fprintf(stderr, "[overlay] opens with Back + %s\n",
                SDL_GameControllerGetStringForButton((SDL_GameControllerButton)b));
    }
    return b;
}
'''
old_btn = "        } else if (b == SDL_CONTROLLER_BUTTON_START) {\n            if (down) s_start_mask |= bit; else s_start_mask &= ~bit;"
new_btn = "        } else if (b == overlay_pair_button()) {\n            if (down) s_start_mask |= bit; else s_start_mask &= ~bit;"
assert s.count(old_decl) == 1 and s.count(old_btn) == 1, "padrao nao encontrado"
s = s.replace(old_decl, new_decl).replace(old_btn, new_btn)
open(p, 'w', encoding='utf-8').write(s)
print("ok")
