/* Shared state of the FIFA 14 adapter. */
#ifndef FIFA14_H
#define FIFA14_H
/* Surface the game renders to (what Android would report as the screen). Set once, when the
 * SDL window is created, from the real display size and the render settings. */
extern int fifa14_w,fifa14_h;
void fifa14_cursor_state(int on,float x,float y);
void fifa14_set_content_size(int,int);
void fifa14_fullscreen_present(int,int);
#endif
