/* FIFA 14 adapter - physical controller -> Android touch contacts.
 * Based on the adapter by Dani (GPL-3.0); rewritten for a dynamic surface size:
 * every coordinate is derived from the surface the game was given (fifa14_w x fifa14_h),
 * not from a fixed 640x480.
 *
 * Modes
 *   cursor  : menus. Stick/D-pad move a pointer, CONFIRM taps, BACK sends Android back.
 *   gamepad : match. Stick/D-pad drive the game's floating joystick, face buttons tap the
 *             on-screen action buttons.
 * The mode follows the match HUD (HUD created -> gamepad, HUD destroyed -> cursor). START inside
 * a match pauses and hands the pointer over; START again goes back to the match. L3 always toggles.
 */
#define _GNU_SOURCE
#include <stdbool.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <dlfcn.h>
#include "so_util.h"
#include "jni.h"
#include "offsets.h"
#include "fifa14.h"

static JNIEnv *je;static jobject ja;static so_module *module;static uintptr_t core;
static void ABI_ATTR(*pointer)(JNIEnv*,jobject,int,int,int,float,float);
static void ABI_ATTR(*back)(JNIEnv*,jobject);
static unsigned char(*button)(void*,int);static short(*axis)(void*,int);
static int down_id,move_id,up_id,cursor=1,show_touch_buttons=1,swap_ab,auto_mode=1,pause_back;
static int held_l3,held_back,held_start;
static float cx,cy;static struct timespec last;
typedef struct{int down;float x,y;} Contact;
static Contact contacts[10];

/* Reference layout in 640x480 units, anchored to the corners. Measured on the RG52 Mini at
 * 1280x720 (scale 1.5) with the game's "Classico" scheme, fixed stick, "Botoes grandes" on:
 * stick 182,566; pass/switch 1056,658; shoot/slide 1220,496; through/2nd defender 1088,528;
 * sprint/tackle 1200,636; pause 1244,27. */
enum{P_STICK,P_PASS,P_SHOOT,P_THROUGH,P_SPRINT,P_PAUSE,P_COUNT};
typedef struct{const char*name;float x,y;int right,bottom;float px,py;} Point;
static Point points[P_COUNT]={
 {"STICK",121,377,0,1},{"PASS",491,439,1,1},{"SHOOT",600,331,1,1},
 {"THROUGH",512,352,1,1},{"SPRINT",587,424,1,1},{"PAUSE",616,18,1,0}};
static float hud_scale=1,stick_radius=48;

static uintptr_t lookup(const char*n){uintptr_t(*fn)(so_module*,const char*)=(void*)(core+HOST_symbol);return fn(module,n);}
static int native_id(const char*n){int ABI_ATTR(*fn)(JNIEnv*,jobject)=(void*)lookup(n);return fn?fn(je,ja):0;}
static int flag(const char*name,int fallback){const char*v=getenv(name);return v&&*v?atoi(v)!=0:fallback;}

/* The HUD is assumed anchored to the screen corners and scaled uniformly. The scale is the
 * surface height over the 480 reference unless FIFA14_HUD_SCALE says otherwise;
 * FIFA14_POS_<NAME>=x,y (surface pixels) overrides a single point. Both exist so a device can be
 * calibrated without a rebuild. */
static void layout(void){
 const char*v=getenv("FIFA14_HUD_SCALE");float s=v&&atof(v)>0?(float)atof(v):fifa14_h/480.f;hud_scale=s;stick_radius=48*s;
 for(int i=0;i<P_COUNT;i++){
  Point*p=points+i;char key[40];float x,y;
  p->px=p->right?fifa14_w-(640-p->x)*s:p->x*s;p->py=p->bottom?fifa14_h-(480-p->y)*s:p->y*s;
  snprintf(key,sizeof(key),"FIFA14_POS_%s",p->name);v=getenv(key);
  if(v&&sscanf(v,"%f,%f",&x,&y)==2){p->px=x;p->py=y;}
  fprintf(stderr,"[fifa14/controls] %s=%.0f,%.0f\n",p->name,p->px,p->py);
 }
 fprintf(stderr,"[fifa14/controls] surface=%dx%d hud_scale=%.3f stick_radius=%.0f\n",fifa14_w,fifa14_h,hud_scale,stick_radius);
}
static void contact(int id,int pressed,float x,float y){
 if(!pointer||id<0||id>=10)return;Contact*c=contacts+id;
 if(pressed){if(!c->down)pointer(je,ja,down_id,1000,id,x,y);else if(x!=c->x||y!=c->y)pointer(je,ja,move_id,1000,id,x,y);}
 else if(c->down)pointer(je,ja,up_id,1000,id,c->x,c->y);
 if(pressed!=c->down)fprintf(stderr,"[fifa14/controls] contact=%d down=%d x=%.0f y=%.0f\n",id,pressed,x,y);
 c->down=pressed;c->x=x;c->y=y;
}
static void release_all(void){for(int i=0;i<10;i++)contact(i,0,contacts[i].x,contacts[i].y);}
static void change_mode(int enabled,const char*why){
 if(cursor==enabled)return;release_all();cursor=enabled;
 fprintf(stderr,"[fifa14/controls] mode=%s (%s)\n",cursor?"menu cursor":"gamepad",why);
}
void fifa14_controls_init(JNIEnv*e,jobject a,so_module*m,uintptr_t h,int initial_cursor){
 je=e;ja=a;module=m;core=h;cursor=initial_cursor;
 show_touch_buttons=flag("FIFA14_TOUCH_BUTTONS",1);swap_ab=flag("FIFA14_SWAP_AB",0);
 auto_mode=flag("FIFA14_AUTO_MODE",1);pause_back=flag("FIFA14_PAUSE_BACK",0);
 pointer=(void*)lookup("Java_com_ea_blast_TouchSurfaceAndroid_NativeOnPointerEvent");
 back=(void*)lookup("Java_com_ea_blast_MainActivity_NativeOnBackPressed");
 down_id=native_id("Java_com_ea_blast_TouchSurfaceAndroid_NativeGetIdRawPointerDown");
 move_id=native_id("Java_com_ea_blast_TouchSurfaceAndroid_NativeGetIdRawPointerMove");
 up_id=native_id("Java_com_ea_blast_TouchSurfaceAndroid_NativeGetIdRawPointerUp");
 /* display.c filters SDL_GameControllerGetButton for the legacy cursor; read the real one. */
 void*sdl=dlopen("libSDL2-2.0.so.0",RTLD_NOW|RTLD_NOLOAD);
 if(sdl){button=dlsym(sdl,"SDL_GameControllerGetButton");axis=dlsym(sdl,"SDL_GameControllerGetAxis");}
 if(!button)button=dlsym(RTLD_NEXT,"SDL_GameControllerGetButton");if(!axis)axis=dlsym(RTLD_NEXT,"SDL_GameControllerGetAxis");
 cx=fifa14_w/2.f;cy=fifa14_h/2.f;layout();
 clock_gettime(CLOCK_MONOTONIC,&last);
 fprintf(stderr,"[fifa14/controls] touch buttons=%s auto_mode=%d swap_ab=%d; match: south pass, east shoot, north/west through, L1/R1/L2/R2 sprint, START pause; L3 mode, R3 FPS\n",show_touch_buttons?"visible":"hidden",auto_mode,swap_ab);
}
void fifa14_controls_tick(void*pad){
 if(!je)return;
 /* Native 1.3.6 draw-only flags; input hit regions stay active. */
 volatile int*hide_pad=(void*)(module->text_base+0x1181c00);
 volatile int*hide_buttons=(void*)(module->text_base+0x1181c04);
 int hidden=!show_touch_buttons;
 if(*hide_pad!=hidden)*hide_pad=hidden;if(*hide_buttons!=hidden)*hide_buttons=hidden;
 /* The match initializer also disables the pad's input state when DISABLE_PAD_RENDERING is
    set. Restore its normal enabled state once per HUD instance (Dani). */
 static uintptr_t restored_hud,seen_hud;uintptr_t hud=*(uintptr_t*)(module->text_base+0x1181938);
 if(hidden&&hud&&hud!=restored_hud){volatile unsigned char*active=(void*)(hud+0xc788);unsigned before=*active;if(before<=1){*active=1;restored_hud=hud;fprintf(stderr,"[fifa14/stick] restored initial pad input state %u->1, HUD=%p\n",before,(void*)hud);}}
 if(hud!=seen_hud){
  fprintf(stderr,"[fifa14/controls] match HUD %p -> %p\n",(void*)seen_hud,(void*)hud);
  if(auto_mode)change_mode(hud==0,hud?"match HUD created":"match HUD destroyed");
  seen_hud=hud;
 }
 struct timespec now;clock_gettime(CLOCK_MONOTONIC,&now);float dt=(now.tv_sec-last.tv_sec)+(now.tv_nsec-last.tv_nsec)/1e9f;last=now;if(dt>.05f)dt=.05f;
 if(pad&&button){
  unsigned char s[15];for(int i=0;i<15;i++)s[i]=button(pad,i);
  int east=s[swap_ab?1:0],south=s[swap_ab?0:1],north=s[2],west=s[3],select=s[4],start=s[6]&&!select;
  int lt=0,rt=0;float x=0,y=0;
  if(axis){short ax=axis(pad,0),ay=axis(pad,1);if(abs(ax)>8000)x=ax/32767.f;if(abs(ay)>8000)y=ay/32767.f;lt=axis(pad,4)>16000;rt=axis(pad,5)>16000;}
  x+=s[14]-s[13];y+=s[12]-s[11];float length=__builtin_sqrtf(x*x+y*y);if(length>1){x/=length;y/=length;}
  if(s[7]&&!held_l3)change_mode(!cursor,"L3");held_l3=s[7];
  if(start&&!held_start&&hud){
   if(!cursor){ /* pause: tap the pause button (or Android back), then give the pointer */
    release_all();
    if(pause_back&&back)back(je,ja);else{contact(6,1,points[P_PAUSE].px,points[P_PAUSE].py);contact(6,0,points[P_PAUSE].px,points[P_PAUSE].py);}
    change_mode(1,"START pause");
   }else{if(back)back(je,ja);change_mode(0,"START resume");}
  }
  held_start=start;
  if(cursor){
   float speed=fifa14_h*.55f;
   cx+=x*speed*dt;cy+=y*speed*dt;if(cx<1)cx=1;if(cx>fifa14_w-2)cx=fifa14_w-2;if(cy<1)cy=1;if(cy>fifa14_h-2)cy=fifa14_h-2;
   contact(0,east,cx,cy);
   if(south&&!held_back&&back)back(je,ja);
  }else{
   /* Floating joystick: put the contact down at its centre first, then move it, so every
      direction starts from neutral. */
   int moving=x!=0||y!=0;float sx=points[P_STICK].px,sy=points[P_STICK].py;
   if(moving&&!contacts[0].down)contact(0,1,sx,sy);
   contact(0,moving,sx+x*stick_radius,sy+y*stick_radius);
   contact(2,south,points[P_PASS].px,points[P_PASS].py);                 /* PASS / SWITCH */
   contact(3,east,points[P_SHOOT].px,points[P_SHOOT].py);                /* SHOOT / SLIDE */
   contact(4,north||west,points[P_THROUGH].px,points[P_THROUGH].py);     /* THROUGH / CALL 2nd DEF */
   contact(5,s[9]||s[10]||lt||rt,points[P_SPRINT].px,points[P_SPRINT].py);/* SPRINT / TACKLE */
  }
  held_back=south;
 }
 /* Test hook: "tap X Y" holds a contact for a few frames (widgets ignore zero-length taps),
    "cursor 0|1" forces the mode. */
 static int tap_frames;static float tap_x,tap_y;
 if(tap_frames>0&&!--tap_frames)contact(8,0,tap_x,tap_y);
 FILE*f=fopen("controls.req","r");if(f){char kind[24];int a=0,b=0;if(fscanf(f,"%23s %d %d",kind,&a,&b)>=2){if(!strcmp(kind,"cursor"))change_mode(a!=0,"controls.req");else if(!strcmp(kind,"tap")&&pointer&&!tap_frames){tap_x=a;tap_y=b;contact(8,1,tap_x,tap_y);tap_frames=5;}}fclose(f);unlink("controls.req");}
 fifa14_cursor_state(cursor,cx,cy);
}
