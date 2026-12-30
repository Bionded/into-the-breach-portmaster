/* The frame limit: 30, 60 or off, chosen by the player; see pace.c. */
#ifndef ITB_PACE_H
#define ITB_PACE_H
#include <stdint.h>
/* A frame of p ms after a swap that returned at time last: when to call the next swap, and when to go on after it. */
void pace_plan(double p, double last, double *swap_at, double *go_at);
/* The length of a frame: whole refreshes, if the screen's refresh is known (else 0). */
double pace_length(int fps, double refresh);
/* Before each frame: 1 if it runs without the limit, to measure the screen. That ends after some seconds. */
int pace_try(int fps, int measured);
/* For each frame at the screen's pace, its length and the wait in its swap: 1 when refresh is known. */
int pace_measure(double frame, double in_swap, double *refresh);
/* For each frame, with its time: the frames per second over the last half second, a new number about twice a second. -1: none yet. */
int pace_rate(double t);
/* A letter of 5x7 squares, a byte per row, as rectangles that do not overlap: their number, at most 35. y counts from the top. */
struct pace_rect { int x, y, w, h, white; };
int pace_strokes(const unsigned char row[7], struct pace_rect *r);
/* The upper left corner of a box of bw x bh pixels at the edge of a screen of w x h, by the digit on a number pad. y counts from the top. */
void pace_place(int digit, int w, int h, int bw, int bh, int *x, int *y);
/* The boxes of the hint and of the frame rate, with their letters' squares of u pixels; and whether they are closer than such a square. */
struct pace_box { int x, y, w, h, u; };
struct pace_box pace_hint_box(int w, int h, int letters);
struct pace_box pace_rate_box(int digit, int w, int h, int letters);
int pace_meet(struct pace_box a, struct pace_box b);
/* White letters on such a box, dark, as rectangles in pixels: their number. PACE_RECTS is enough for the hint and the number. */
enum { PACE_RECTS = 128 };
int pace_text(const char *s, struct pace_box b, struct pace_rect *r);
/* After the game is loaded and the settings are read. */
void pace_init(void);
/* In place of SDL_GL_SwapWindow; swap draws the scaled picture and calls the real one. */
void pace_swap(void *win, void (*swap)(void *));
/* An SDL_Event: 1 if it belongs to our button combination and the game must not see it. */
int pace_event(const void *event);
/* The hint for a new limit and the frame rate, drawn just before the real swap. */
void pace_draw(void *win);
/* From itb_macos_shim.c: SDL2's own function, although this library defines one with that name. */
void *pace_next_symbol(const char *name);
/* Read or change one instruction of the game. */
int code_is(uintptr_t at, uint32_t word);
int code_set(uintptr_t at, uint32_t word);
/* Calls of the game that go to a function of ours instead: all of them, or 0 if one is not there. */
struct call { uintptr_t at; uint32_t bl; void *to; };
int redirect(const struct call *calls, int n);
#endif
