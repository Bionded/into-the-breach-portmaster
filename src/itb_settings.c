/*
 * The settings screen before the game: a list of the values of conf/port_settings.txt, changed with the pad.
 *   itb_settings         shows it. The launcher does that at the first start, and when R2 is held while the port starts.
 *   itb_settings r2      asks whether R2 is held: watches the pads until its standard input is closed, exit code 0 if it was seen.
 *   itb_settings message <text> <seconds>   shows a message of the launcher, until then or until a button is pressed. Exit code 0: it was shown.
 * The launcher gives SDL a mapping in which "a" is the lower and "b" the right face button, whatever the firmware says, and in
 * ITB_SYSTEM_CONFIRM which of them confirms without a choice of the player (bottom or right).
 * Whatever goes wrong in here, the game starts: the launcher does not look at the exit code.
 * Modelled on the option list of the PortMaster port of The Binding of Isaac: Rebirth. No code of it is in here.
 */
#define _GNU_SOURCE
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb_truetype.h"
#pragma GCC diagnostic pop
#include "itb_settings_text.h"
#include "scale.h"
#include "settings.h"

/* ---- The list ---- */

enum row { START, BUTTON, FPS, SHOW, PLACE, SPEED, TEXT, ROWS };
enum key { K_UP, K_DOWN, K_LEFT, K_RIGHT, K_LOWER_BUTTON, K_RIGHT_BUTTON, K_START };

static struct screen {
	enum row row;
	int text_matters;            /* 0: "text" changes nothing on a screen of this size */
	double auto_speed;           /* what pointer_speed=auto is here */
	enum confirm system_confirm; /* what confirm_button=auto is here; CONFIRM_AUTO: not known */
	unsigned changed;            /* a bit for each row */
} screen;

static void screen_init(int w, int h, const char *system_confirm)
{
	int aw = w, ah = h, lw = w, lh = h, nw = w, nh = h;
	scale_pick(w, h, TEXT_AUTO, &aw, &ah); scale_pick(w, h, TEXT_LARGE, &lw, &lh); scale_pick(w, h, TEXT_NORMAL, &nw, &nh);
	screen = (struct screen){ .text_matters = aw != lw || aw != nw || ah != lh || ah != nh, .auto_speed = 1 };
	if (settings.text == TEXT_LARGE) aw = lw;
	if (settings.text == TEXT_NORMAL) aw = nw;
	if (w > aw) screen.auto_speed = 1.25; /* ENLARGED_SPEED in itb_macos_shim.c */
	if (system_confirm) screen.system_confirm = strcmp(system_confirm, "bottom") ? CONFIRM_RIGHT : CONFIRM_BOTTOM;
}
static int visible(enum row r) { return r == PLACE ? settings.show_fps : r == TEXT ? screen.text_matters : 1; }

static int step(const int *v, int n, int now, int by)
{
	int i = 0;
	while (i < n && v[i] != now) i++;
	return v[(i % n + by + n) % n];
}
static void change(int by)
{
	static const int fps[] = { 30, 60, 0 }, places[] = { 7, 8, 9, 6, 3, 2, 1, 4 }; /* once around the screen */
	switch (screen.row) {
	case BUTTON: settings.confirm = (enum confirm)step((const int[]){ CONFIRM_AUTO, CONFIRM_BOTTOM, CONFIRM_RIGHT }, 3, settings.confirm, by); break;
	case FPS: settings.fps = step(fps, 3, settings.fps, by); break;
	case SHOW: settings.show_fps = !settings.show_fps; break;
	case PLACE: settings.fps_position = step(places, 8, settings.fps_position, by); break;
	case TEXT: settings.text = (enum text_size)step((const int[]){ TEXT_AUTO, TEXT_NORMAL, TEXT_LARGE }, 3, settings.text, by); break;
	case SPEED: { /* automatic, 0.5, 0.75 ... 3. A number of the player's own between two of them goes to the next */
		double q = settings.speed * 4, n = by > 0 ? floor(q + 1e-6) + 1 : ceil(q - 1e-6) - 1;
		if (!settings.speed) n = by > 0 ? 2 : 12;
		settings.speed = n < 2 || n > 12 ? 0 : n / 4;
		break;
	}
	default: return;
	}
	screen.changed |= 1u << screen.row;
}
/* Returns 1 when the game is to start. */
static int press(enum key k)
{
	if (k == K_START) return 1;
	if (k == K_LEFT || k == K_RIGHT) { change(k == K_LEFT ? -1 : 1); return 0; }
	if (k == K_UP || k == K_DOWN) {
		int r = screen.row, by = k == K_UP ? ROWS - 1 : 1;
		do r = (r + by) % ROWS; while (!visible((enum row)r));
		screen.row = (enum row)r;
		return 0;
	}
	if (screen.row == BUTTON) { /* the one that is pressed is the choice */
		settings.confirm = k == K_LOWER_BUTTON ? CONFIRM_BOTTOM : CONFIRM_RIGHT;
		screen.changed |= 1u << BUTTON;
		return 0;
	}
	/* Without a choice both are OK, with one the other goes back to the first line. */
	if (settings.confirm != CONFIRM_AUTO && (settings.confirm == CONFIRM_BOTTOM) != (k == K_LOWER_BUTTON)) { screen.row = START; return 0; }
	if (screen.row == START) return 1;
	change(1);
	return 0;
}
/* The value of a line of the file. */
static const char *file_value(enum row r)
{
	static char s[16];
	switch (r) {
	case BUTTON: return settings.confirm == CONFIRM_BOTTOM ? "bottom" : settings.confirm == CONFIRM_RIGHT ? "right" : "auto";
	case FPS: return settings.fps == 30 ? "30" : settings.fps ? "60" : "off";
	case SHOW: return settings.show_fps ? "on" : "off";
	case PLACE: snprintf(s, sizeof s, "%d", settings.fps_position); return s;
	case TEXT: return settings.text == TEXT_LARGE ? "large" : settings.text == TEXT_NORMAL ? "normal" : "auto";
	default: break;
	}
	if (!settings.speed) return "auto";
	int n = (int)(settings.speed * 100 + 0.5); /* without the locale's decimal point */
	snprintf(s, sizeof s, n % 100 ? n % 10 ? "%d.%02d" : "%d.%d" : "%d", n / 100, n % 10 ? n % 100 : n % 100 / 10);
	return s;
}
static void save(void)
{
	static const char *const name[ROWS] = { NULL, "confirm_button", "fps", "show_fps", "fps_position", "pointer_speed", "text" };
	for (int r = START + 1; r < ROWS; r++) if (screen.changed & 1u << r) settings_save(name[r], file_value((enum row)r));
	screen.changed = 0;
}

/* ---- Drawing, into memory. All sizes are in units of a screen of 480 lines (or of 640 columns, if it is narrower). ---- */

typedef uint32_t color;
enum { BACK = 0x0f1420, PANEL = 0x1a2233, EDGE = 0x3d4c66, BRIGHT = 0xf2f4f8, DIM = 0x9fb0c8, MARK = 0xffc83d, DARK = 0x10141d };
enum { W = 640, H = 480, LEFT = 24, ROW_Y = 66, ROW_H = 40, HELP_Y = 356, HELP_H = 72, VALUE_X = 316, VALUE_W = 286 };
static struct { color *px; int w, h; double unit, x0, y0; } pic;
static stbtt_fontinfo font[2]; /* normal, bold */
static int cut_off; /* texts that did not fit; for the test */

static void dot(int x, int y, color c, double a)
{
	if (x < 0 || y < 0 || x >= pic.w || y >= pic.h || a <= 0) return;
	color *p = &pic.px[y * pic.w + x], o = *p, r = 0;
	if (a > 1) a = 1;
	for (int s = 0; s < 24; s += 8) r |= (color)((double)(o >> s & 255) * (1 - a) + (double)(c >> s & 255) * a + 0.5) << s;
	*p = r | 0xff000000u;
}
/* A rectangle with round corners; line > 0: only its edge. */
static void box(double x, double y, double w, double h, double r, double line, color c)
{
	double u = pic.unit, X = pic.x0 + x * u, Y = pic.y0 + y * u, hw = w * u / 2, hh = h * u / 2, mx = X + hw, my = Y + hh;
	r *= u; line = line > 0 && line * u < 1 ? 1 : line * u;
	for (int j = (int)Y - 1; j <= (int)(Y + 2 * hh) + 1; j++)
		for (int i = (int)X - 1; i <= (int)(X + 2 * hw) + 1; i++) {
			double dx = fabs(i + 0.5 - mx) - hw + r, dy = fabs(j + 0.5 - my) - hh + r;
			double d = (dx > 0 && dy > 0 ? hypot(dx, dy) : fmax(fmax(dx, dy), 0)) + fmin(fmax(dx, dy), 0) - r; /* distance to the edge, < 0 inside */
			if (line > 0 && d < -line - 1) continue;
			double a = fmin(1, fmax(0, 0.5 - d));
			if (line > 0) a -= fmin(1, fmax(0, 0.5 - d - line));
			dot(i, j, c, a);
		}
}
static void circle(double x, double y, double r, double line, color c) { box(x - r, y - r, 2 * r, 2 * r, r, line, c); }
static void arrow(double x, double y, double s, int right, color c)
{
	double u = pic.unit, X = pic.x0 + x * u, Y = pic.y0 + y * u;
	s *= u;
	for (int j = (int)(Y - s) - 1; j <= (int)(Y + s) + 1; j++)
		for (int i = (int)(X - s) - 1; i <= (int)(X + s) + 1; i++) {
			double along = (right ? i + 0.5 - X : X - i - 0.5) + s / 2; /* 0 at the base, s at the tip */
			dot(i, j, c, fmin(fmin(1, along + 0.5), (s - along) - fabs(j + 0.5 - Y) + 0.5));
		}
}

static const char *utf8(const char *s, int *c)
{
	const unsigned char *p = (const unsigned char *)s;
	int n = *p < 0x80 ? 0 : *p >= 0xf0 ? 3 : *p >= 0xe0 ? 2 : 1;
	*c = n ? *p & (0x3f >> n) : *p;
	for (p++; n-- && *p; p++) *c = *c << 6 | (*p & 0x3f);
	return (const char *)p;
}
static double width(int bold, double size, const char *s, const char *end)
{
	double w = 0, k = stbtt_ScaleForPixelHeight(&font[bold], (float)size);
	int c, adv;
	while (s < end && *s) { s = utf8(s, &c); stbtt_GetCodepointHMetrics(&font[bold], c, &adv, NULL); w += adv * k; }
	return w;
}
/* y: the middle of the line. align: 0 left of x, 1 centred on x. max: the room it has. */
static void text_part(int bold, double size, double x, double y, int align, double max, color col, const char *s, const char *end)
{
	double w = width(bold, size, s, end), u = pic.unit;
	stbtt_fontinfo *f = &font[bold];
	float k = stbtt_ScaleForPixelHeight(f, (float)(size * u));
	int c, adv;
	if (w > max) { cut_off++; fprintf(stderr, "itb_settings: %.0f of %.0f units: %s\n", w, max, s); }
	if (align) x -= w / 2;
	double px = pic.x0 + x * u;
	int base = (int)(pic.y0 + y * u + size * u * 0.31 + 0.5);
	while (s < end && *s) {
		s = utf8(s, &c);
		int gw, gh, ox, oy;
		unsigned char *g = stbtt_GetCodepointBitmapSubpixel(f, k, k, (float)(px - floor(px)), 0, c, &gw, &gh, &ox, &oy);
		for (int j = 0; g && j < gh; j++) for (int i = 0; i < gw; i++) dot((int)floor(px) + ox + i, base + oy + j, col, g[j * gw + i] / 255.0);
		stbtt_FreeBitmap(g, NULL);
		stbtt_GetCodepointHMetrics(f, c, &adv, NULL);
		px += adv * k;
	}
}
static void text(int bold, double size, double x, double y, int align, double max, color c, const char *s)
{
	text_part(bold, size, x, y, align, max, c, s, s + strlen(s));
}
/* Breaks at spaces. */
static void paragraph(double size, double x, double y, double max, int lines, double line_h, color c, const char *s)
{
	while (*s) {
		const char *end = s, *p = s;
		do {
			p += strcspn(p, " ");
			if (end != s && width(0, size, s, p) > max) break;
			end = p;
			if (*p) p++;
		} while (*end);
		if (lines-- <= 0) { cut_off++; fprintf(stderr, "itb_settings: no room for: %s\n", s); return; }
		text_part(0, size, x, y, 0, max, c, s, end);
		y += line_h;
		s = *end ? end + 1 : end;
	}
}

/* The four face buttons, so that nobody has to think about letters. */
static void draw_buttons(double x, double y, enum confirm on, color c)
{
	circle(x, y - 9, 5, 1.5, EDGE); circle(x - 9, y, 5, 1.5, EDGE);
	circle(x, y + 9, 5.5, on == CONFIRM_BOTTOM ? 0 : 1.5, on == CONFIRM_BOTTOM ? c : DIM);
	circle(x + 9, y, 5.5, on == CONFIRM_RIGHT ? 0 : 1.5, on == CONFIRM_RIGHT ? c : DIM);
}
static void draw_place(double x, double y, int place, color c)
{
	int col = (place - 1) % 3, row = 2 - (place - 1) / 3;
	box(x - 16, y - 11, 32, 22, 2, 1.5, DIM);
	box(x - 13 + col * 9.5, y - 8 + row * 5.5, 7, 5, 0, 0, c);
}
static const char *shown_value(enum row r, char *s, size_t n)
{
	enum confirm c = settings.confirm ? settings.confirm : screen.system_confirm;
	const char *a = NULL;
	switch (r) {
	case BUTTON: a = T[!c ? T_AUTO : (settings.confirm ? T_LOWER : T_AUTO_LOWER) + (c == CONFIRM_RIGHT)]; break;
	case FPS: a = settings.fps ? file_value(r) : T[T_OFF]; break;
	case SHOW: a = settings.show_fps ? T[T_ON] : T[T_OFF]; break;
	case PLACE: a = T[T_PLACE_1 + settings.fps_position - 1]; break;
	case SPEED: if (settings.speed) a = file_value(r); else snprintf(s, n, T[T_AUTO_IS], screen.auto_speed > 1 ? "1.25" : "1"); break;
	case TEXT: a = settings.text == TEXT_LARGE ? T[T_LARGE] : settings.text == TEXT_NORMAL ? T[T_NORMAL] : T[T_AUTO]; break;
	default: a = "";
	}
	if (a) snprintf(s, n, "%s", a);
	return s;
}
static void clear(void)
{
	pic.unit = fmin((double)pic.w / W, (double)pic.h / H);
	pic.x0 = (pic.w - W * pic.unit) / 2; pic.y0 = (pic.h - H * pic.unit) / 2;
	for (int i = 0; i < pic.w * pic.h; i++) pic.px[i] = 0xff000000u | BACK;
}
static void draw_message(const char *s)
{
	clear();
	text(1, 27, LEFT, 32, 0, W - 2 * LEFT, BRIGHT, T[T_TITLE]);
	paragraph(23, LEFT, 90, W - 2 * LEFT, 11, 31, BRIGHT, s);
	box(LEFT, HELP_Y + HELP_H, W - 2 * LEFT, 1.5, 0, 0, EDGE);
	text(1, 16, W / 2.0, 454, 1, W - 2 * LEFT, MARK, T[T_GO_ON]);
}
static void draw(void)
{
	double y = ROW_Y;
	char s[128];
	clear();
	text(1, 27, LEFT, 32, 0, 330, BRIGHT, T[T_TITLE]);
	text(0, 19, W - LEFT - width(0, 19, T[T_SUBTITLE], T[T_SUBTITLE] + strlen(T[T_SUBTITLE])), 34, 0, 250, DIM, T[T_SUBTITLE]);
	for (int r = START; r < ROWS; r++) {
		if (!visible((enum row)r)) continue;
		int on = r == (int)screen.row;
		double m = y + ROW_H / 2.0 - 2;
		if (r == START) {
			box(LEFT, y, W - 2 * LEFT, ROW_H - 4, 5, on ? 0 : 2, MARK);
			text(1, 23, W / 2.0, m, 1, W - 2 * LEFT - 20, on ? DARK : MARK, T[T_START]);
			y += ROW_H + 2;
			continue;
		}
		box(LEFT, y, W - 2 * LEFT, ROW_H - 4, 5, 0, PANEL);
		if (on) box(LEFT, y, W - 2 * LEFT, ROW_H - 4, 5, 2, MARK);
		text(on, 21, LEFT + 12 + (r == PLACE ? 18 : 0), m, 0, VALUE_X - LEFT - 16 - (r == PLACE ? 18 : 0), on ? BRIGHT : DIM, T[T_ROW + r]);
		double left = VALUE_X + 16, right = VALUE_X + VALUE_W - 16, icon = 46; /* room for a small picture */
		if (on) { arrow(left - 6, m, 8, 0, MARK); arrow(right + 6, m, 8, 1, MARK); }
		if (r == BUTTON) { draw_buttons(right - 26, m, settings.confirm ? settings.confirm : screen.system_confirm, MARK); }
		if (r == PLACE) { draw_place(right - 26, m, settings.fps_position, MARK); }
		text(1, 21, (left + right - icon) / 2, m, 1, right - left - icon - 8, on ? MARK : BRIGHT, shown_value((enum row)r, s, sizeof s));
		y += ROW_H;
	}
	const char *help = T[T_HELP + screen.row];
	if (screen.row == START && settings.confirm) help = T[settings.confirm == CONFIRM_BOTTOM ? T_HELP_START_LOWER : T_HELP_START_RIGHT];
	paragraph(18, LEFT + 4, HELP_Y + 12, W - 2 * LEFT - 8, 3, 23, BRIGHT, help);
	box(LEFT, HELP_Y + HELP_H, W - 2 * LEFT, 1.5, 0, 0, EDGE);
	text(0, 16, W / 2.0, 444, 1, W - 2 * LEFT, DIM, T[T_KEYS]);
	text(1, 16, W / 2.0, 464, 1, W - 2 * LEFT, MARK, T[T_AGAIN]);
}

static int load_fonts(const char *folder)
{
	static const char *const file[2] = { "DejaVuSansCondensed.ttf", "DejaVuSansCondensed-Bold.ttf" };
	for (int i = 0; i < 2; i++) {
		char path[4096];
		snprintf(path, sizeof path, "%s/%s", folder, file[i]);
		FILE *f = fopen(path, "rb");
		unsigned char *d = f ? malloc(1 << 21) : NULL; /* they stay until the end */
		size_t n = d ? fread(d, 1, 1 << 21, f) : 0;
		if (f) fclose(f);
		if (n < 1000 || !stbtt_InitFont(&font[i], d, stbtt_GetFontOffsetForIndex(d, 0))) { fprintf(stderr, "itb_settings: no font %s\n", path); return 0; }
	}
	return 1;
}

#ifndef SCREEN_TEST
#include <SDL2/SDL.h>

/* ---- Pads ---- */

enum { PRESSED = 20000, RELEASED = 8000, SETTLE = 250 };
static SDL_GameController *pads[16];
static Uint32 ready; /* until then presses do not count: the button that chose the game in the front end can still be down */

static int r2_at_open; /* it was down already when its pad was opened */

static void open_pad(int index)
{
	if (!SDL_IsGameController(index)) return;
	/* As a controller SDL takes every trigger that is an axis to be released until it moves. As a joystick it tells where it is. */
	SDL_Joystick *j = SDL_JoystickOpen(index);
	Sint16 axis[16] = { 0 };
	SDL_JoystickUpdate();
	for (int i = 0; j && i < 16 && i < SDL_JoystickNumAxes(j); i++) axis[i] = SDL_JoystickGetAxis(j, i);
	SDL_GameController *c = SDL_GameControllerOpen(index);
	if (j) SDL_JoystickClose(j);
	if (!c) return;
	SDL_GameControllerButtonBind r2 = SDL_GameControllerGetBindForAxis(c, SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
	if (r2.bindType == SDL_CONTROLLER_BINDTYPE_AXIS && r2.value.axis >= 0 && r2.value.axis < 16 && axis[r2.value.axis] > PRESSED) r2_at_open = 1;
	for (int i = 0; i < 16; i++) {
		if (pads[i] == c) { SDL_GameControllerClose(c); return; } /* open already */
		if (!pads[i]) { pads[i] = c; ready = SDL_GetTicks() + SETTLE; return; }
	}
	SDL_GameControllerClose(c);
}
static int r2_held(void)
{
	for (int i = 0; i < 16; i++) if (pads[i] && SDL_GameControllerGetAxis(pads[i], SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > PRESSED) return 1;
	return 0;
}
static int anything_held(void)
{
	for (int i = 0; i < 16; i++) {
		if (!pads[i]) continue;
		for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX; b++) if (SDL_GameControllerGetButton(pads[i], (SDL_GameControllerButton)b)) return 1;
		if (SDL_GameControllerGetAxis(pads[i], SDL_CONTROLLER_AXIS_TRIGGERLEFT) > RELEASED || SDL_GameControllerGetAxis(pads[i], SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > RELEASED) return 1;
	}
	return 0;
}

static int watch_r2(void)
{
	struct pollfd in = { 0, POLLIN, 0 };
	SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1"); /* there is no window */
	alarm(60); /* the launcher waits for the answer: never for long */
	if (SDL_Init(SDL_INIT_GAMECONTROLLER)) return 2;
	for (int i = 0; i < SDL_NumJoysticks(); i++) open_pad(i);
	for (;;) {
		int last = poll(&in, 1, 0) > 0; /* before the look at the pads: so there is at least one */
		SDL_GameControllerUpdate();
		if (r2_at_open || r2_held()) return 0;
		if (last) return 1;
		poll(&in, 1, 15);
	}
}

/* ---- The window ---- */

static volatile sig_atomic_t stop;
static void on_signal(int s) { (void)s; stop = 1; }

/* message: NULL shows the settings */
static int show(const char *message, Uint32 ms)
{
	SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
	SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
	alarm(15); /* a display that never comes must not keep the game from starting */
	if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER)) { fprintf(stderr, "itb_settings: %s\n", SDL_GetError()); return 1; }
	SDL_ShowCursor(SDL_DISABLE);
	SDL_Window *win = SDL_CreateWindow("Into the Breach", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, W, H, SDL_WINDOW_FULLSCREEN_DESKTOP);
	SDL_Renderer *ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_PRESENTVSYNC) : NULL;
	SDL_Rect screen_size;
	if (!ren || SDL_GetDisplayBounds(0, &screen_size) || !load_fonts("fonts")) { fprintf(stderr, "itb_settings: %s\n", SDL_GetError()); return 1; }
	settings_load();
	screen_init(screen_size.w, screen_size.h, getenv("ITB_SYSTEM_CONFIRM"));
	struct sigaction act = { .sa_handler = on_signal };
	sigaction(SIGTERM, &act, NULL); sigaction(SIGINT, &act, NULL); sigaction(SIGHUP, &act, NULL);

	SDL_Texture *tex = NULL;
	int dirty = 1, start = 0, held = -1, first = 1; /* held: the direction that is down */
	int stick = -1;
	Uint32 end = 0, again = 0, no_pad = SDL_GetTicks() + 10000;
	while (!stop && !start) {
		SDL_Event e;
		int w, h, k = -1;
		if (!SDL_GetRendererOutputSize(ren, &w, &h) && w > 0 && h > 0 && (w != pic.w || h != pic.h)) {
			SDL_DestroyTexture(tex); free(pic.px);
			pic.w = w; pic.h = h; pic.px = malloc((size_t)w * (size_t)h * sizeof *pic.px);
			tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
			if (!pic.px || !tex) { fprintf(stderr, "itb_settings: %s\n", SDL_GetError()); break; }
			dirty = 1;
		}
		if (dirty && tex) { if (message) draw_message(message); else draw(); SDL_UpdateTexture(tex, NULL, pic.px, pic.w * (int)sizeof *pic.px); }
		dirty = 0;
		SDL_RenderClear(ren);
		if (tex) SDL_RenderCopy(ren, tex, NULL, NULL);
		SDL_RenderPresent(ren);
		if (first) { first = 0; alarm(0); if (message) end = SDL_GetTicks() + ms; else fprintf(stderr, "itb_settings: %dx%d, up after %u ms\n", pic.w, pic.h, SDL_GetTicks()); }

		for (int got = SDL_WaitEventTimeout(&e, 50); got && !start; got = SDL_PollEvent(&e)) {
			int counts = SDL_TICKS_PASSED(SDL_GetTicks(), ready);
			k = -1;
			if (e.type == SDL_QUIT) stop = 1;
			else if (e.type == SDL_CONTROLLERDEVICEADDED) open_pad(e.cdevice.which);
			else if (e.type == SDL_CONTROLLERDEVICEREMOVED) {
				for (int i = 0; i < 16; i++) if (pads[i] && pads[i] == SDL_GameControllerFromInstanceID(e.cdevice.which)) { SDL_GameControllerClose(pads[i]); pads[i] = NULL; }
				held = stick = -1;
			} else if (e.type == SDL_CONTROLLERBUTTONDOWN) switch (e.cbutton.button) {
				case SDL_CONTROLLER_BUTTON_DPAD_UP: k = K_UP; break;
				case SDL_CONTROLLER_BUTTON_DPAD_DOWN: k = K_DOWN; break;
				case SDL_CONTROLLER_BUTTON_DPAD_LEFT: k = K_LEFT; break;
				case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: k = K_RIGHT; break;
				case SDL_CONTROLLER_BUTTON_A: k = K_LOWER_BUTTON; break;
				case SDL_CONTROLLER_BUTTON_B: k = K_RIGHT_BUTTON; break;
				case SDL_CONTROLLER_BUTTON_START: k = K_START; break;
				default: break;
			} else if (e.type == SDL_CONTROLLERBUTTONUP) {
				if (e.cbutton.button >= SDL_CONTROLLER_BUTTON_DPAD_UP && e.cbutton.button <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT) held = -1;
			} else if (e.type == SDL_CONTROLLERAXISMOTION && e.caxis.axis <= SDL_CONTROLLER_AXIS_LEFTY) {
				int y = e.caxis.axis == SDL_CONTROLLER_AXIS_LEFTY, v = e.caxis.value, d = v < 0 ? (y ? K_UP : K_LEFT) : (y ? K_DOWN : K_RIGHT);
				if (stick < 0 && abs(v) > PRESSED) k = stick = d;
				else if (stick >= 0 && (stick == K_UP || stick == K_DOWN) == y && abs(v) < RELEASED) stick = held = -1;
			} else if (e.type == SDL_KEYDOWN && !e.key.repeat) switch (e.key.keysym.sym) { /* a keyboard, for other devices */
				case SDLK_UP: k = K_UP; break;
				case SDLK_DOWN: k = K_DOWN; break;
				case SDLK_LEFT: k = K_LEFT; break;
				case SDLK_RIGHT: k = K_RIGHT; break;
				case SDLK_RETURN: case SDLK_ESCAPE: k = K_START; break;
				default: break;
			} else if (e.type == SDL_KEYUP) held = -1;
			if (k < 0 || !counts) continue;
			if (message) { start = 1; continue; }
			if (k <= K_RIGHT) { held = k; again = SDL_GetTicks() + 450; }
			start = press((enum key)k);
			dirty = 1;
		}
		if (held >= 0 && !start && SDL_TICKS_PASSED(SDL_GetTicks(), again)) { press((enum key)held); again = SDL_GetTicks() + 130; dirty = 1; }
		if (message) { if (SDL_TICKS_PASSED(SDL_GetTicks(), end)) break; continue; }
		int any = 0;
		for (int i = 0; i < 16; i++) any |= pads[i] != NULL;
		if (any || SDL_GetKeyboardFocus()) no_pad = SDL_GetTicks() + 10000;
		if (!any && SDL_TICKS_PASSED(SDL_GetTicks(), no_pad)) { fprintf(stderr, "itb_settings: no controller, the game starts\n"); break; }
	}
	alarm(10);
	if (!message) save();
	/* What is still held would reach the game. */
	for (Uint32 end = SDL_GetTicks() + 3000; !stop && anything_held() && !SDL_TICKS_PASSED(SDL_GetTicks(), end); SDL_Delay(15)) SDL_PumpEvents();
	if (!message) fprintf(stderr, "itb_settings: closed after %u ms\n", SDL_GetTicks());
	SDL_Quit();
	return first; /* 1: nothing was seen */
}

int main(int argc, char **argv)
{
	if (argc > 1 && !strcmp(argv[1], "r2")) return watch_r2();
	if (argc > 3 && !strcmp(argv[1], "message")) return show(argv[2], (Uint32)atoi(argv[3]) * 1000);
	return show(NULL, 0);
}
#endif
