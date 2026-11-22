#!/usr/bin/env python3
"""Turns Dani's display.c / host.c (fixed 640x480, Spanish) into the dynamic-size versions.
Run once on a fresh copy of the reference sources; every replacement must match exactly once."""
import sys
from pathlib import Path

SRC = Path(__file__).resolve().parents[1] / 'src'


def patch(name, pairs):
    p = SRC / name
    t = p.read_text(encoding='utf-8')
    for old, new, *count in pairs:
        n = count[0] if count else 1
        if t.count(old) != n:
            sys.exit(f'{name}: expected {n} match(es) of {old!r}, found {t.count(old)}')
        t = t.replace(old, new)
    p.write_text(t, encoding='utf-8', newline='\n')
    print('patched', name)


SIZE_FN = r'''
int fifa14_w=640,fifa14_h=480;
/* Surface given to the game: the real display, times the render scale. FIFA14_RENDER_W/H (set by
 * the launcher only when the ini has explicit numbers) win over the scale. */
static void choose_surface(void*win){
 int pw=0,ph=0;void(*size)(void*,int*,int*)=dlsym(RTLD_NEXT,"SDL_GetWindowSize");
 if(size&&win)size(win,&pw,&ph);
 if(pw<320||ph<240){struct{unsigned format;int w,h,rate;void*data;}mode={0};int(*current)(int,void*)=dlsym(RTLD_NEXT,"SDL_GetCurrentDisplayMode");if(current&&!current(0,&mode)){pw=mode.w;ph=mode.h;}}
 if(pw<320||ph<240){pw=640;ph=480;}
 const char*v=getenv("FIFA14_RENDER_SCALE");double scale=v?atof(v):1;if(scale<.25||scale>1)scale=1;
 int w=(int)(pw*scale/2+.5)*2,h=(int)(ph*scale/2+.5)*2;
 const char*ew=getenv("FIFA14_RENDER_W"),*eh=getenv("FIFA14_RENDER_H");
 if(ew&&eh&&atoi(ew)>=320&&atoi(eh)>=240&&atoi(ew)<=pw&&atoi(eh)<=ph){w=atoi(ew)&~1;h=atoi(eh)&~1;}
 fifa14_w=w;fifa14_h=h;cursor_x=w/2.f;cursor_y=h/2.f;
 /* The host's DisplayAndroidDelegate answers GetDefaultWidth/Height from these (640x480 if
    unset); the engine compares them with the surface, so they must agree. */
 char number[16];snprintf(number,sizeof(number),"%d",w);setenv("MASSEFFECT_SCREEN_W",number,1);snprintf(number,sizeof(number),"%d",h);setenv("MASSEFFECT_SCREEN_H",number,1);
 fprintf(stderr,"[fifa14/display] display=%dx%d scale=%.2f surface=%dx%d\n",pw,ph,scale,w,h);
}
'''

patch('display.c', [
    ('void fifa14_set_content_size(int,int);\nvoid fifa14_fullscreen_present(int,int);\n', '#include "fifa14.h"\n'),
    ('static float cursor_x=320,cursor_y=240;\n', 'static float cursor_x=320,cursor_y=240;\n' + SIZE_FN),
    # legacy SDL mouse cursor: clamp to the surface
    ('if(cursor_x>638)cursor_x=638;if(cursor_y<1)cursor_y=1;if(cursor_y>478)cursor_y=478;',
     'if(cursor_x>fifa14_w-2)cursor_x=fifa14_w-2;if(cursor_y<1)cursor_y=1;if(cursor_y>fifa14_h-2)cursor_y=fifa14_h-2;'),
    # pointer drawn over the presented image: the surface fills the drawable
    ('int dw=w,dh=w*3/4;if(dh>h){dh=h;dw=h*4/3;}int px=(w-dw)/2+(int)(cursor_x*dw/640),py=(h-dh)/2+dh-(int)(cursor_y*dh/480);',
     'int dw=w,dh=(int)((long long)w*fifa14_h/fifa14_w);if(dh>h){dh=h;dw=(int)((long long)h*fifa14_w/fifa14_h);}int px=(w-dw)/2+(int)(cursor_x*dw/fifa14_w),py=(h-dh)/2+dh-(int)(cursor_y*dh/fifa14_h);int k=h>=600?2:1;'),
    ('scissor(px-7,py-2,15,5);clear(0x4000);scissor(px-2,py-7,5,15);clear(0x4000);',
     'scissor(px-7*k,py-2*k,15*k,5*k);clear(0x4000);scissor(px-2*k,py-7*k,5*k,15*k);clear(0x4000);'),
    ('scissor(px-6,py,13,1);clear(0x4000);scissor(px,py-6,1,13);clear(0x4000);',
     'scissor(px-6*k,py-k/2,13*k,k);clear(0x4000);scissor(px-k/2,py-6*k,k,13*k);clear(0x4000);'),
    ('window=fn?fn(t,x,y,w,h,flags):NULL;fifa14_set_content_size(640,480);return window;',
     'window=fn?fn(t,x,y,w,h,flags):NULL;choose_surface(window);fifa14_set_content_size(fifa14_w,fifa14_h);return window;'),
    ('void SDL_GetWindowSize(void *win,int*w,int*h){if(w)*w=640;if(h)*h=480;}',
     'void SDL_GetWindowSize(void *win,int*w,int*h){if(w)*w=fifa14_w;if(h)*h=fifa14_h;}'),
])

LANG_FN = r'''
/* Language the fake Java side reports. FIFA14_LANG=pt_BR (default), es_ES, en_US ... */
static char lang_locale[16]="pt_BR",lang_code[8]="pt",lang_country[8]="BR";
static void language_init(void){
 const char*v=getenv("FIFA14_LANG");if(!v||strlen(v)<2||strlen(v)>10)return;
 snprintf(lang_locale,sizeof(lang_locale),"%s",v);snprintf(lang_code,sizeof(lang_code),"%.2s",v);
 const char*c=strchr(v,'_');if(c&&c[1])snprintf(lang_country,sizeof(lang_country),"%.3s",c+1);else{snprintf(lang_country,sizeof(lang_country),"%.2s",v);for(char*q=lang_country;*q;q++)if(*q>='a'&&*q<='z')*q-=32;snprintf(lang_locale,sizeof(lang_locale),"%s_%s",lang_code,lang_country);}
 fprintf(stderr,"[fifa14/java] language=%s locale=%s country=%s\n",lang_code,lang_locale,lang_country);
}
'''

patch('host.c', [
    ('#include "imports.h"\n', '#include "imports.h"\n#include "fifa14.h"\n' + LANG_FN),
    ('return original->NewStringUTF(e,"es");', 'return original->NewStringUTF(e,lang_code);'),
    ('return original->NewStringUTF(e,"es_ES");', 'return original->NewStringUTF(e,lang_locale);', 2),
    ('return original->NewStringUTF(e,"ES");', 'return original->NewStringUTF(e,lang_country);'),
    ('return 640;if(strstr(n,"Height")||!strcmp(n,"heightPixels")||!strcmp(n,"height"))return 480;',
     'return fifa14_w;if(strstr(n,"Height")||!strcmp(n,"heightPixels")||!strcmp(n,"height"))return fifa14_h;'),
    ('setenv("SDL_NO_SIGNAL_HANDLERS","1",1);', 'setenv("SDL_NO_SIGNAL_HANDLERS","1",1);language_init();'),
    ('if(resize)resize(env,activity,640,480);', 'if(resize)resize(env,activity,fifa14_w,fifa14_h);'),
    ('dt_numeric_imports();fifa14_wide_imports();', 'dt_numeric_imports();fifa14_wide_imports();fifa14_largefile_imports();'),
    ('void fifa14_wide_imports(void);\n', 'void fifa14_wide_imports(void);\nvoid fifa14_largefile_imports(void);\n'),
])
