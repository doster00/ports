import os
import re
p = os.path.expanduser('~/bo3/xboxrecomp/src/overlay/overlay_ui.cpp')
s = open(p, encoding='utf-8').read()
i = s.index('fprintf(stderr, "[overlay] opens with Back + %s"')
j = s.index('SDL_GameControllerGetStringForButton((SDL_GameControllerButton)b));', i)
s = s[:i] + 'fprintf(stderr, "[overlay] opens with Back + %s%c",\n                ' + s[j:j+len('SDL_GameControllerGetStringForButton((SDL_GameControllerButton)b)')] + ', 10);' + s[j+len('SDL_GameControllerGetStringForButton((SDL_GameControllerButton)b));'):]
open(p, 'w', encoding='utf-8').write(s)
print("ok")
