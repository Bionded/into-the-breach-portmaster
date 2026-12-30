/* Draw the game in another size than the screen and scale the picture; see scale.c. */
#ifndef ITB_SCALE_H
#define ITB_SCALE_H
#include "settings.h"
/* Drawing size for a screen: its shape, and no smaller than the game accepts. 0: the game needs no help. */
int scale_pick(int sw, int sh, enum text_size text, int *vw, int *vh);
/* A position on the screen (real size r) as a position in the drawing (size v). */
int scale_pos(int p, int r, int v);
/* An edge in the drawing (size v) as an edge on the screen (size r). */
int scale_edge(int p, int v, int r);
/* Before SDL_CreateWindow: 1 if scaling is on; then size, position and flags are those for the screen. */
int scale_window(int *x, int *y, int *w, int *h, unsigned *flags);
int scale_active(void);
/* How many times larger than drawn the picture is on the screen; 1 where it is not enlarged. */
double scale_enlarged(void);
/* A window size the game asked for is ignored: it is told the drawing size again. */
void scale_resize_ignored(void);
/* Around the real SDL_GL_SwapWindow. */
void scale_before_swap(void);
void scale_after_swap(void);
/* Rectangles on the screen of w x h pixels, white or dark, over the finished picture. 0: this OpenGL cannot. */
struct pace_rect;
int scale_draw(const struct pace_rect *r, int n, int w, int h);
/* In place of GL's own: framebuffer 0 is the drawing. */
void glBindFramebuffer(unsigned target, unsigned id);
#endif
