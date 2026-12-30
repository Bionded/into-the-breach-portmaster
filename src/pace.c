/*
 * Frame limit: 30, 60 or off. The player's choice is the line "fps=" in the settings file (settings.c). In the game, holding
 * L1 and R1 and pressing Select takes the next one, shows it for a moment and writes it to the file.
 *
 * The buffer swap waits for the screen (vsync), except with "off", and that is the pace at 60; sleeping comes in only where a
 * driver does not wait. At 30 the driver has a free buffer and never waits, so our clock counts two refreshes. Screens are not
 * exactly 60 Hz, and a wrong length shows a picture too long or too short every few seconds. So the first frames run at the
 * screen's pace and are measured. The game may never reach that pace, so this ends after 1200 frames, or 240 after a change in
 * the game, and 33.3 ms has to do.
 *
 * Two instructions of the game are changed for this (Steam's macOS build 1.2.93; another version stays as it is). The game moves
 * everything by the time that passed, but by 1/32 s at most per frame, so at 30 it would run too slowly: that step is raised.
 * And its own limit of 16.8 ms per frame misses a refresh every three seconds and allows nothing faster: it is skipped.
 *
 * With show_fps=on the frames that are really shown are counted here too, and the number is drawn like the hint.
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "pace.h"

void pace_plan(double p, double last, double *swap_at, double *go_at)
{
	*swap_at = p > 20 ? last + p - 10 : last; /* the middle between two refreshes */
	*go_at = last + p;
}

double pace_length(int fps, double refresh)
{
	if (fps == 60) return 1000.0 / 61; /* a little short, so that a 60 Hz screen decides */
	if (refresh <= 0) return 1000.0 / fps;
	return (double)(int)(1000.0 / fps / refresh + 0.5) * refresh;
}

int pace_try(int fps, int measured)
{
	static int left = 1200, before = -1;
	if (before >= 0 && fps != before && left > 240) left = 240;
	before = fps;
	return fps && !measured && left > 0 && left--;
}

/* A single frame may come late: the next one is shorter then, and the mean stays right. So the means of groups are compared; a
 * picture that was shown twice makes its group's mean half a millisecond longer. The first group does not count: after a slow
 * frame the driver's free buffers make some short ones. */
int pace_measure(double frame, double in_swap, double *refresh)
{
	enum { GROUP = 30, GROUPS = 4 };
	static double sum, low, high, all;
	static int n = -GROUP;
	if (in_swap < 1 || frame > 24) { n = -GROUP; return 0; }
	if (n < 0) { n++; return 0; }
	if (n % GROUP == 0) sum = 0;
	if (n == 0) all = 0;
	sum += frame; all += frame;
	if (++n % GROUP) return 0;
	double mean = sum / GROUP;
	if (n == GROUP || mean < low) low = mean;
	if (n == GROUP || mean > high) high = mean;
	if (high > 18 || high - low > 0.35) { n = -GROUP; return 0; }
	if (n < GROUP * GROUPS) return 0;
	*refresh = all / n;
	n = -GROUP;
	return 1;
}

int pace_rate(double t)
{
	static double from;
	static int n = -1, shown = -1;
	if (n++ < 0) { from = t; return shown; }
	if (t - from < 500) return shown;
	shown = (int)(n * 1000 / (t - from) + 0.5);
	from = t; n = 0;
	return shown;
}

/* Letters of 5x7 squares, a bit for each. */
static const struct { char c; unsigned char row[7]; } font[] = {
	{ '0', { 14, 17, 17, 17, 17, 17, 14 } }, { '1', { 4, 12, 4, 4, 4, 4, 14 } }, { '2', { 30, 1, 1, 14, 16, 16, 31 } },
	{ '3', { 30, 1, 1, 14, 1, 1, 30 } }, { '4', { 17, 17, 17, 31, 1, 1, 1 } }, { '5', { 31, 16, 16, 30, 1, 1, 30 } },
	{ '6', { 14, 16, 16, 30, 17, 17, 14 } }, { '7', { 31, 1, 1, 2, 4, 4, 4 } }, { '8', { 14, 17, 17, 14, 17, 17, 14 } },
	{ '9', { 14, 17, 17, 15, 1, 1, 14 } },
	{ 'F', { 31, 16, 16, 30, 16, 16, 16 } }, { 'I', { 31, 4, 4, 4, 4, 4, 31 } }, { 'L', { 16, 16, 16, 16, 16, 16, 31 } },
	{ 'M', { 17, 27, 21, 21, 17, 17, 17 } }, { 'N', { 17, 25, 21, 21, 19, 17, 17 } }, { 'O', { 14, 17, 17, 17, 17, 17, 14 } },
	{ 'P', { 30, 17, 17, 30, 16, 16, 16 } }, { 'S', { 15, 16, 16, 14, 1, 1, 30 } }, { 'T', { 31, 4, 4, 4, 4, 4, 4 } },
};
/* As few rectangles as possible: less to send for each frame. */
int pace_strokes(const unsigned char row[7], struct pace_rect *r)
{
	unsigned char left[7];
	int n = 0;
	memcpy(left, row, 7);
	for (int y = 0; y < 7; y++)
		for (int x = 0; x < 5; x++) {
			int w = 0, h = 1;
			while (x + w < 5 && left[y] >> (4 - x - w) & 1) w++;
			if (!w) continue;
			while (w == 1 && y + h < 7 && left[y + h] >> (4 - x) & 1) h++;
			for (int i = 0; i < h; i++) left[y + i] &= (unsigned char)~(((1 << w) - 1) << (5 - x - w));
			r[n++] = (struct pace_rect){ x, y, w, h, 1 };
		}
	return n;
}

/* The edge of dark squares around the letters. The number's is thin, because the game's
 * "End Turn" button is close to the top left corner. */
enum { HINT_EDGE = 3, RATE_EDGE = 1 };
static struct pace_box box_of(int letters, int u, int edge)
{
	return (struct pace_box){ 0, 0, (letters * 6 - 1 + 2 * edge) * u, (7 + 2 * edge) * u, u };
}
void pace_place(int digit, int w, int h, int bw, int bh, int *x, int *y)
{
	*x = (w - bw) * ((digit - 1) % 3) / 2;
	*y = (h - bh) * (2 - (digit - 1) / 3) / 2;
}
struct pace_box pace_hint_box(int w, int h, int letters)
{
	struct pace_box b = box_of(letters, h / 160 > 1 ? h / 160 : 2, HINT_EDGE);
	b.x = (w - b.w) / 2; b.y = 8 * b.u;
	return b;
}
/* Right at the edge of the screen: the dark edge is the distance, and the game loses the least. */
struct pace_box pace_rate_box(int digit, int w, int h, int letters)
{
	struct pace_box b = box_of(letters, h / 240 > 1 ? h / 240 : 2, RATE_EDGE);
	pace_place(digit, w, h, b.w, b.h, &b.x, &b.y);
	return b;
}
int pace_text(const char *s, struct pace_box b, struct pace_rect *r)
{
	int n = 1, edge = (b.h / b.u - 7) / 2;
	r[0] = (struct pace_rect){ b.x, b.y, b.w, b.h, 0 };
	for (int i = 0; s[i]; i++)
		for (size_t g = 0; g < sizeof font / sizeof *font; g++) {
			if (font[g].c != s[i]) continue;
			struct pace_rect *q = r + n;
			int k = pace_strokes(font[g].row, q);
			for (int j = 0; j < k; j++)
				q[j] = (struct pace_rect){ b.x + (edge + i * 6 + q[j].x) * b.u, b.y + (edge + q[j].y) * b.u, q[j].w * b.u, q[j].h * b.u, 1 };
			n += k;
		}
	return n;
}
int pace_meet(struct pace_box a, struct pace_box b)
{
	int gap = a.u > b.u ? a.u : b.u;
	return a.x < b.x + b.w + gap && b.x < a.x + a.w + gap && a.y < b.y + b.h + gap && b.y < a.y + a.h + gap;
}

#ifndef PACE_TEST
#include <SDL2/SDL.h>
#include "scale.h"
#include "settings.h"

#define fps settings.fps /* 0: off */
static double hint_until;
static const int order[] = { 60, 30, 0 };
static const char *const names[] = { "60 FPS", "30 FPS", "NO LIMIT" };
static int which(void) { return fps == 60 ? 0 : fps == 30 ? 1 : 2; }

static double now(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6;
}
static void sleep_until(double ms)
{
	struct timespec t = { (time_t)(ms / 1e3), 0 };
	t.tv_nsec = (long)((ms - (double)t.tv_sec * 1e3) * 1e6);
	while (clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, NULL) != 0) { }
}

/* ---- the limit ---- */

int itb_swap_interval(int) __asm__("SDL_GL_SetSwapInterval");
static int (*real_interval)(int);

static void apply(void)
{
	static const struct { uintptr_t at; uint32_t was, is; int when; } code[] = {
		{ 0x100036068, 0x1e2c1001, 0x1e2e1001, 30 }, /* at 30: longest step: 1/2 of 1/16 s, becomes 1/16 s */
		{ 0x10018d9f0, 0x34000280, 0x14000014, 0 },  /* always: the game's own limit, "if on" becomes "never" */
	};
	static int known = -1;
	if (known < 0) {
		known = code_is(code[0].at, code[0].was) && code_is(code[1].at, code[1].was);
		if (!known) dprintf(2, "itb_pace: other game version: 30 runs a little slowly, off stays at 60\n");
	}
	for (int i = 0; i < 2 && known; i++) code_set(code[i].at, !code[i].when || fps == code[i].when ? code[i].is : code[i].was);
	if (real_interval) real_interval(fps ? 1 : 0);
	dprintf(2, "itb_pace: %s\n", names[which()]);
}

void pace_init(void) { apply(); }

/* The game asks for vsync according to its own option; the player's limit decides here. */
int itb_swap_interval(int n)
{
	(void)n;
	if (!real_interval) *(void **)&real_interval = pace_next_symbol("SDL_GL_SetSwapInterval");
	return real_interval(fps ? 1 : 0);
}

static double refresh; /* 0: not known */
static int measured;
static void measure(double frame, double in_swap)
{
	if ((measured = pace_measure(frame, in_swap, &refresh))) dprintf(2, "itb_pace: the screen shows a picture every %.3f ms\n", refresh);
}

void pace_swap(void *win, void (*swap)(void *))
{
	static double last;
	double swap_at, go_at, t = now();
	int measuring = pace_try(fps, measured);
	if (!fps || measuring) { /* no sleep of ours while measuring: only then the swap waits for the screen */
		swap(win);
		double end = now();
		if (measuring) measure(end - last, end - t);
		last = end;
		return;
	}
	pace_plan(pace_length(fps, refresh), last, &swap_at, &go_at);
	if (t < swap_at) sleep_until(swap_at);
	swap(win);
	double end = now();
	if (end < go_at) {
		sleep_until(go_at);
		end = go_at; /* not now(): waking up late must not add up */
	}
	last = end;
}

/* ---- L1 + R1 + Select ---- */

int pace_event(const void *event)
{
	static int l1, r1, taken;
	const SDL_Event *e = event;
	if (e->type != SDL_CONTROLLERBUTTONDOWN && e->type != SDL_CONTROLLERBUTTONUP) return 0;
	int down = e->type == SDL_CONTROLLERBUTTONDOWN;
	if (e->cbutton.button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER) l1 = down;
	if (e->cbutton.button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) r1 = down;
	if (e->cbutton.button != SDL_CONTROLLER_BUTTON_BACK) return 0;
	if (!down) { int t = taken; taken = 0; return t; }
	if (!l1 || !r1) return 0;
	taken = 1;
	fps = order[(which() + 1) % 3];
	apply();
	settings_save_fps();
	hint_until = now() + 1500;
	return 1;
}

/* ---- the hint and the frame rate: all their rectangles are one draw call ---- */

void pace_draw(void *win)
{
	if (!settings.show_fps && !hint_until) return;
	double t = now();
	int rate = settings.show_fps ? pace_rate(t) : -1;
	if (t >= hint_until) hint_until = 0;
	if (rate < 0 && !hint_until) return;
	struct pace_rect r[PACE_RECTS];
	struct pace_box hint = { 0 };
	int w = 0, h = 0, n = 0;
	SDL_GL_GetDrawableSize(win, &w, &h);
	if (hint_until) {
		const char *s = names[which()];
		hint = pace_hint_box(w, h, (int)strlen(s));
		n = pace_text(s, hint, r);
	}
	if (rate >= 0) {
		char s[8];
		snprintf(s, sizeof s, "%d", rate > 999 ? 999 : rate);
		struct pace_box b = pace_rate_box(settings.fps_position, w, h, (int)strlen(s));
		if (!hint_until || !pace_meet(hint, b)) n += pace_text(s, b, r + n);
	}
	if (!scale_draw(r, n, w, h)) { hint_until = 0; settings.show_fps = 0; }
}
#endif
