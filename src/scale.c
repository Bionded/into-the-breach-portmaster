/*
 * The game draws for at least 1024x720. On a smaller screen this file gives it a larger drawing area of the screen's shape
 * (1024x768 for 640x480): framebuffer 0 becomes a texture, which is scaled to the screen at every buffer swap. Window size,
 * display size and mouse positions are converted.
 * On a much larger screen the game enlarges only the board and leaves text and panels small. There the drawing area is
 * smaller than the screen (1280x720 for 1920x1080), so that everything grows.
 * Screens from 1024x720 to 1280x720 get no texture; the game is only told their size.
 * Where OpenGL refuses the texture, the game's viewports are scaled instead: the whole picture, with rougher text.
 *
 * This is part of the library that stands in for SDL2 and libGL; what is not defined here falls through to the real ones.
 *
 * The player's setting text=large or text=normal changes the choice (settings.c). For debugging:
 * ITB_DRAW=<w>x<h>  drawing size instead of the chosen one; ITB_DRAW=0 turns scaling off.
 * ITB_NO_FBO=1      as if OpenGL refused the texture.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "input.h"
#include "pace.h"
#include "scale.h"

/* The smallest size the game draws for, and the window it opens by itself. */
enum { MIN_W = 1024, MIN_H = 720, FIRST_W = 1280, FIRST_H = 720 };

int scale_pick(int w, int h, enum text_size text, int *ow, int *oh)
{
	int mw, mh; /* the smallest drawing in the screen's shape */
	if (w <= 0 || h <= 0) return 0;
	if ((long)MIN_W * h >= (long)MIN_H * w) { mw = MIN_W; mh = (int)(((long)MIN_W * h + w / 2) / w); }
	else { mh = MIN_H; mw = (int)(((long)MIN_H * w + h / 2) / h); }
	mw += mw & 1; mh += mh & 1;
	/* The game fits. Enlarging by less than a quarter is not worth soft edges, unless the player wants large text. */
	if (w >= MIN_W && h >= MIN_H && (text == TEXT_NORMAL || h <= mh || (text == TEXT_AUTO && 4L * h < 5L * mh))) {
		if (w >= FIRST_W && h >= FIRST_H) return 0;
		mw = w; mh = h; /* but the game must be told */
	}
	*ow = mw; *oh = mh;
	return 1;
}

int scale_pos(int p, int r, int v)
{
	/* the middle of the screen pixel, so that no edge is preferred */
	int q = (int)(((2 * (long)p + 1) * v) / (2 * (long)r));
	return q < 0 ? 0 : q >= v ? v - 1 : q;
}

int scale_edge(int p, int v, int r)
{
	long n = 2L * p * r + v, d = 2L * v; /* to the nearest, also below 0 */
	return (int)(n >= 0 ? n / d : -((-n + d - 1) / d));
}

#ifndef SCALE_TEST
static int sw, sh, vw, vh; /* screen and drawing size; vw == 0: scaling is off */

/* dlvsym: the macOS shim defines a dlsym of its own. */
static void *next(const char *name)
{
	static void *(*real)(void *, const char *);
	if (!real) real = (void *(*)(void *, const char *))dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.17");
	return real(RTLD_NEXT, name);
}
#define REAL(ret, name, ...) static ret (*real)(__VA_ARGS__); if (!real) real = (ret (*)(__VA_ARGS__))next(name)

/* ---- SDL: sizes and positions ---- */

static int resize_pending;
static uint32_t window_id;

int scale_active(void) { return vw != 0; }
double scale_enlarged(void) { return vw && sw > vw ? (double)sw / vw : 1; }
void scale_resize_ignored(void) { resize_pending = 1; }

struct rect { int x, y, w, h; };
static int real_bounds(int display, struct rect *r)
{
	REAL(int, "SDL_GetDisplayBounds", int, struct rect *);
	return real(display, r);
}

int scale_window(int *x, int *y, int *w, int *h, unsigned *flags)
{
	struct rect r;
	const char *s = getenv("ITB_DRAW");
	if (real_bounds(0, &r) != 0) return 0;
	if (s && sscanf(s, "%dx%d", &vw, &vh) == 2 && vw > 0 && vh > 0) { }
	else if ((s && !strcmp(s, "0")) || !scale_pick(r.w, r.h, settings.text, &vw, &vh)) { vw = 0; return 0; }
	sw = r.w; sh = r.h;
	*x = r.x; *y = r.y; *w = sw; *h = sh;
	*flags = (*flags & ~0x20u) | 0x10u; /* borderless, not resizable */
	resize_pending = 1;
	dprintf(2, "itb_scale: screen %dx%d, drawing %dx%d\n", sw, sh, vw, vh);
	return 1;
}

void SDL_GetWindowSize(void *win, int *w, int *h)
{
	REAL(void, "SDL_GetWindowSize", void *, int *, int *);
	if (!vw) { real(win, w, h); return; }
	if (w) *w = vw;
	if (h) *h = vh;
}

int SDL_GetDisplayBounds(int display, struct rect *r)
{
	int e = real_bounds(display, r);
	if (!e && vw) { r->w = vw; r->h = vh; }
	return e;
}

struct mode { uint32_t format; int w, h, hz; void *data; };
int SDL_GetCurrentDisplayMode(int display, struct mode *m)
{
	REAL(int, "SDL_GetCurrentDisplayMode", int, struct mode *);
	int e = real(display, m);
	if (!e && vw) { m->w = vw; m->h = vh; }
	return e;
}

void SDL_SetWindowPosition(void *win, int x, int y)
{
	REAL(void, "SDL_SetWindowPosition", void *, int, int);
	if (!vw) real(win, x, y);
}

int SDL_SetWindowFullscreen(void *win, uint32_t flags)
{
	REAL(int, "SDL_SetWindowFullscreen", void *, uint32_t);
	if (!vw) return real(win, flags);
	resize_pending = 1; /* the window already covers the screen */
	return 0;
}

uint32_t SDL_GetMouseState(int *x, int *y)
{
	REAL(uint32_t, "SDL_GetMouseState", int *, int *);
	uint32_t b = real(x, y);
	if (vw && x) *x = scale_pos(*x, sw, vw);
	if (vw && y) *y = scale_pos(*y, sh, vh);
	return b;
}

/* The parts of SDL_Event used here. Motion and button events have x and y at the same place. */
union event {
	uint32_t type;
	struct { uint32_t type, time, window; uint8_t id, pad[3]; int32_t w, h; } win;
	struct { uint32_t type, time, window, which, state; int32_t x, y, dx, dy; } mouse;
	uint8_t all[56];
};
enum { EV_WINDOW = 0x200, EV_MOTION = 0x400, EV_DOWN, EV_UP, WIN_RESIZED = 5, WIN_SIZE_CHANGED };

int SDL_PollEvent(union event *e)
{
	REAL(int, "SDL_PollEvent", union event *);
	if (!e) return real(e);
	if (vw && resize_pending) {
		/* The game starts with 1280x720 and learns its size from this event only. */
		resize_pending = 0;
		memset(e, 0, sizeof *e);
		e->win.type = EV_WINDOW; e->win.window = window_id; e->win.id = WIN_RESIZED;
		e->win.w = vw; e->win.h = vh;
		return 1;
	}
	int r = real(e);
	while (r && pace_event(e)) r = real(e); /* our own button combination */
	if (r) input_event(e);
	if (!r || !vw) return r;
	if (e->type == EV_WINDOW && (e->win.id == WIN_RESIZED || e->win.id == WIN_SIZE_CHANGED)) {
		e->win.w = vw; e->win.h = vh;
	} else if (e->type == EV_MOTION || e->type == EV_DOWN || e->type == EV_UP) {
		e->mouse.x = scale_pos(e->mouse.x, sw, vw);
		e->mouse.y = scale_pos(e->mouse.y, sh, vh);
		if (e->type == EV_MOTION) { e->mouse.dx = e->mouse.dx * vw / sw; e->mouse.dy = e->mouse.dy * vh / sh; }
	}
	return r;
}

/* ---- GL: framebuffer 0 is our texture ---- */

enum { FB = 0x8D40, FB_READ = 0x8CA8, FB_DRAW = 0x8CA9, RB = 0x8D41, TEX2D = 0x0DE1, RGBA = 0x1908, UBYTE = 0x1401,
       MIN_F = 0x2801, MAG_F = 0x2800, WRAP_S = 0x2802, WRAP_T = 0x2803, LINEAR = 0x2601, CLAMP_EDGE = 0x812F,
       COLOR0 = 0x8CE0, DEPTH_AT = 0x8D00, STENCIL_AT = 0x8D20, D24S8 = 0x88F0, DEPTH_STENCIL = 0x84F9, U24_8 = 0x84FA, NEAREST = 0x2600, COMPLETE = 0x8CD5,
       ALL_BITS = 0x4500, VIEWPORT = 0x0BA2, COLOR_MASK = 0x0C23, PROGRAM = 0x8B8D, ACTIVE_TEX = 0x84E0,
       TEX_BOUND = 0x8069, TEX0 = 0x84C0, VERTEX_SH = 0x8B31, FRAGMENT_SH = 0x8B30, LINKED = 0x8B82, TRIANGLES = 4, STRIP = 5 };

static unsigned fbo, tex, rbo, prog, bound; /* bound: what the game believes */
static int direct, vp[4]; /* direct: no texture, the game draws on the screen with scaled viewports; vp: the last one it set there */

#define GL(ret, name, ...) static ret (*name)(__VA_ARGS__)
GL(void, BindFramebuffer, unsigned, unsigned);
GL(void, GenFramebuffers, int, unsigned *);
GL(void, FramebufferTexture2D, unsigned, unsigned, unsigned, unsigned, int);
GL(void, GenRenderbuffers, int, unsigned *);
GL(void, BindRenderbuffer, unsigned, unsigned);
GL(void, RenderbufferStorage, unsigned, unsigned, int, int);
GL(void, FramebufferRenderbuffer, unsigned, unsigned, unsigned, unsigned);
GL(unsigned, CheckFramebufferStatus, unsigned);
GL(void, GenTextures, int, unsigned *);
GL(void, BindTexture, unsigned, unsigned);
GL(void, TexImage2D, unsigned, int, int, int, int, int, unsigned, unsigned, const void *);
GL(void, TexParameteri, unsigned, unsigned, int);
GL(unsigned char, IsEnabled, unsigned);
GL(void, Enable, unsigned);
GL(void, Disable, unsigned);
GL(void, Clear, unsigned);
GL(void, GetIntegerv, unsigned, int *);
GL(void, GetFloatv, unsigned, float *);
GL(void, ActiveTexture, unsigned);
GL(void, Viewport, int, int, int, int);
GL(void, ColorMask, unsigned char, unsigned char, unsigned char, unsigned char);
GL(unsigned, CreateShader, unsigned);
GL(void, ShaderSource, unsigned, int, const char *const *, const int *);
GL(void, CompileShader, unsigned);
GL(unsigned, CreateProgram, void);
GL(void, AttachShader, unsigned, unsigned);
GL(void, LinkProgram, unsigned);
GL(void, GetProgramiv, unsigned, unsigned, int *);
GL(void, GetProgramInfoLog, unsigned, int, int *, char *);
GL(void, UseProgram, unsigned);
GL(int, GetUniformLocation, unsigned, const char *);
GL(void, Uniform1i, int, int);
GL(void, Uniform2f, int, float, float);
GL(void, Begin, unsigned);
GL(void, End, void);
GL(void, TexCoord2f, float, float);
GL(void, Vertex2f, float, float);
GL(void, Vertex3f, float, float, float);

static void *real_proc(const char *name)
{
	REAL(void *, "glXGetProcAddressARB", const char *);
	return real ? real(name) : NULL;
}

static int load_gl(void)
{
#define LOAD(n) if (!(*(void **)&n = real_proc("gl" #n))) { dprintf(2, "itb_scale: gl" #n " missing\n"); return 0; }
	LOAD(BindFramebuffer) LOAD(GenFramebuffers) LOAD(FramebufferTexture2D) LOAD(GenRenderbuffers)
	LOAD(BindRenderbuffer) LOAD(RenderbufferStorage) LOAD(FramebufferRenderbuffer) LOAD(CheckFramebufferStatus)
	LOAD(GenTextures) LOAD(BindTexture) LOAD(TexImage2D) LOAD(TexParameteri)
	LOAD(IsEnabled) LOAD(Enable) LOAD(Disable) LOAD(Clear) LOAD(GetIntegerv) LOAD(GetFloatv)
	LOAD(ActiveTexture) LOAD(Viewport) LOAD(ColorMask) LOAD(CreateShader) LOAD(ShaderSource) LOAD(CompileShader)
	LOAD(CreateProgram) LOAD(AttachShader) LOAD(LinkProgram) LOAD(GetProgramiv) LOAD(GetProgramInfoLog)
	LOAD(UseProgram) LOAD(GetUniformLocation) LOAD(Uniform1i) LOAD(Uniform2f) LOAD(Begin) LOAD(End)
	LOAD(TexCoord2f) LOAD(Vertex2f) LOAD(Vertex3f)
	return 1;
}

/* Not glBlitFramebuffer: gl4es takes the target's size from its own GLX window and draws nothing when SDL made the context
 * through EGL. The shader also filters better: four bilinear samples, each a quarter of a screen pixel off the middle, cover
 * all texels under a pixel of a small screen. */
static unsigned shader(unsigned kind, const char *text)
{
	unsigned s = CreateShader(kind);
	ShaderSource(s, 1, &text, NULL);
	CompileShader(s);
	return s;
}

static unsigned program(const char *vertex, const char *fragment)
{
	int ok = 0;
	unsigned p = CreateProgram();
	AttachShader(p, shader(VERTEX_SH, vertex));
	AttachShader(p, shader(FRAGMENT_SH, fragment));
	LinkProgram(p);
	GetProgramiv(p, LINKED, &ok);
	if (ok) return p;
	char log[512] = "";
	GetProgramInfoLog(p, sizeof log, NULL, log);
	dprintf(2, "itb_scale: shader: %s\n", log);
	return 0;
}

static int make_program(void)
{
	int old = 0;
	prog = program(
		"varying vec2 p;\nvoid main() { p = gl_MultiTexCoord0.xy; gl_Position = gl_Vertex; }\n",
		"uniform sampler2D t;\nuniform vec2 d;\nvarying vec2 p;\n"
		"void main() {\n"
		"  vec3 c = texture2D(t, p + d).rgb + texture2D(t, p - d).rgb\n"
		"         + texture2D(t, p + vec2(d.x, -d.y)).rgb + texture2D(t, p + vec2(-d.x, d.y)).rgb;\n"
		"  gl_FragColor = vec4(c * 0.25, 1.0);\n}\n");
	if (!prog) return 0;
	GetIntegerv(PROGRAM, &old);
	UseProgram(prog);
	Uniform1i(GetUniformLocation(prog, "t"), 0);
	Uniform2f(GetUniformLocation(prog, "d"), 0.25f / (float)sw, 0.25f / (float)sh);
	UseProgram((unsigned)old);
	return 1;
}

/* Size and filter of the texture that is bound. */
static void texture(int inside, unsigned format, unsigned type, int filter)
{
	TexParameteri(TEX2D, MIN_F, filter);
	TexParameteri(TEX2D, MAG_F, filter);
	TexParameteri(TEX2D, WRAP_S, CLAMP_EDGE);
	TexParameteri(TEX2D, WRAP_T, CLAMP_EDGE);
	TexImage2D(TEX2D, 0, inside, vw, vh, 0, format, type, NULL);
}

static void make_target(void)
{
	int old = 0;
	if (!vw || (vw == sw && vh == sh) || fbo || !load_gl() || !make_program()) return;
	GetIntegerv(TEX_BOUND, &old);
	GenTextures(1, &tex);
	BindTexture(TEX2D, tex);
	texture(RGBA, RGBA, UBYTE, LINEAR);
	BindTexture(TEX2D, (unsigned)old);
	GenFramebuffers(1, &fbo);
	BindFramebuffer(FB, fbo);
	FramebufferTexture2D(FB, COLOR0, TEX2D, tex, 0);
	GenRenderbuffers(1, &rbo);
	BindRenderbuffer(RB, rbo);
	RenderbufferStorage(RB, D24S8, vw, vh);
	BindRenderbuffer(RB, 0);
	FramebufferRenderbuffer(FB, DEPTH_AT, RB, rbo);
	FramebufferRenderbuffer(FB, STENCIL_AT, RB, rbo);
	unsigned s = CheckFramebufferStatus(FB);
	if (getenv("ITB_NO_FBO")) s = 0;
	else if (s != COMPLETE) {
		/* PowerVR through gl4es (TrimUI Brick) takes depth and stencil together only as a texture. The game uses both. */
		unsigned both;
		FramebufferRenderbuffer(FB, DEPTH_AT, RB, 0);
		FramebufferRenderbuffer(FB, STENCIL_AT, RB, 0);
		GenTextures(1, &both);
		BindTexture(TEX2D, both);
		texture(D24S8, DEPTH_STENCIL, U24_8, NEAREST);
		BindTexture(TEX2D, (unsigned)old);
		FramebufferTexture2D(FB, DEPTH_AT, TEX2D, both, 0);
		FramebufferTexture2D(FB, STENCIL_AT, TEX2D, both, 0);
		unsigned first = s;
		s = CheckFramebufferStatus(FB);
		dprintf(2, "itb_scale: framebuffer status %x, with a depth texture %x\n", first, s);
	}
	if (s != COMPLETE) {
		/* The game must not be told the screen's size: below 1024x720 it asks for a larger window again and again and draws nothing. */
		BindFramebuffer(FB, 0);
		fbo = 0; direct = 1; vp[2] = vw; vp[3] = vh;
		Viewport(0, 0, sw, sh);
		dprintf(2, "itb_scale: no framebuffer, drawing straight on the screen\n");
		return;
	}
	Clear(ALL_BITS);
}

static void bind_framebuffer(unsigned target, unsigned id)
{
	if (!BindFramebuffer) *(void **)&BindFramebuffer = real_proc("glBindFramebuffer");
	bound = id;
	BindFramebuffer(target, id ? id : fbo);
}
void glBindFramebuffer(unsigned target, unsigned id) { bind_framebuffer(target, id); }
void glBindFramebufferEXT(unsigned target, unsigned id) { bind_framebuffer(target, id); }

/* Without the texture: a rectangle of the drawing as one of the screen. Both edges are converted, so that neighbours still touch. */
static void on_screen(int *x, int *y, int *w, int *h)
{
	int r = *x + *w, t = *y + *h;
	*x = scale_edge(*x, vw, sw); *y = scale_edge(*y, vh, sh);
	*w = scale_edge(r, vw, sw) - *x; *h = scale_edge(t, vh, sh) - *y;
}
void glViewport(int x, int y, int w, int h)
{
	REAL(void, "glViewport", int, int, int, int);
	if (direct && !bound && w >= 0 && h >= 0) {
		vp[0] = x; vp[1] = y; vp[2] = w; vp[3] = h;
		on_screen(&x, &y, &w, &h);
	}
	real(x, y, w, h);
}
void glScissor(int x, int y, int w, int h)
{
	REAL(void, "glScissor", int, int, int, int);
	if (direct && !bound && w >= 0 && h >= 0) on_screen(&x, &y, &w, &h);
	real(x, y, w, h);
}
void glGetIntegerv(unsigned name, int *v)
{
	REAL(void, "glGetIntegerv", unsigned, int *);
	if (direct && !bound && name == VIEWPORT) memcpy(v, vp, sizeof vp); /* what the game sets again later */
	else real(name, v);
}

void *glXGetProcAddressARB(const char *name)
{
	if (!strcmp(name, "glBindFramebuffer") || !strcmp(name, "glBindFramebufferEXT")) return (void *)bind_framebuffer;
	return real_proc(name);
}
void *glXGetProcAddress(const char *name) { return glXGetProcAddressARB(name); }

void *SDL_GL_CreateContext(void *win)
{
	REAL(void *, "SDL_GL_CreateContext", void *);
	static uint32_t (*id)(void *);
	void *c = real(win);
	if (!id) id = (uint32_t (*)(void *))next("SDL_GetWindowID");
	window_id = id(win);
	/* gl4es asks the driver for its limits when it is loaded, before there is a display. Where that fails (Mali for GBM: GKD Pixel 2)
	 * it must ask again now: without the answers it refuses framebuffers and most textures. The function comes from our patch, so
	 * another libGL does not have it. */
	int (*init)(void) = c ? (int (*)(void))next("gl4es_init_on_context") : NULL;
	int again = init ? init() : 0;
	if (again) {
		fflush(stdout); /* its answers, for log.txt: what is still in the buffer is lost when the game ends */
		dprintf(2, "itb_scale: gl4es asked the game's context: %s\n", again > 0 ? "done" : "no answer");
	}
	if (c) make_target();
	return c;
}

/* The game's state that our own drawing changes. */
static const unsigned caps[] = { 0x0C11, 0x0BE2, 0x0B71, 0x0B90, 0x0B44, 0x0BC0 }; /* scissor, blend, depth, stencil, cull, alpha test */
enum { CAPS = sizeof caps / sizeof *caps };
struct state { unsigned char on[CAPS]; int vp[4], program; float mask[4]; };
static void state_ours(struct state *s, int w, int h)
{
	for (int i = 0; i < CAPS; i++) if ((s->on[i] = IsEnabled(caps[i]))) Disable(caps[i]);
	GetIntegerv(VIEWPORT, s->vp);
	GetFloatv(COLOR_MASK, s->mask); /* gl4es' glGetIntegerv fills only the first of the four */
	GetIntegerv(PROGRAM, &s->program);
	Viewport(0, 0, w, h);
	ColorMask(1, 1, 1, 1);
}
static void state_game(const struct state *s)
{
	UseProgram((unsigned)s->program);
	ColorMask(s->mask[0] != 0, s->mask[1] != 0, s->mask[2] != 0, s->mask[3] != 0);
	Viewport(s->vp[0], s->vp[1], s->vp[2], s->vp[3]);
	for (int i = 0; i < CAPS; i++) if (s->on[i]) Enable(caps[i]);
}

void scale_before_swap(void)
{
	struct state s;
	int unit, old;
	if (!fbo) return;
	BindFramebuffer(FB, 0);
	state_ours(&s, sw, sh);
	GetIntegerv(ACTIVE_TEX, &unit);
	ActiveTexture(TEX0);
	GetIntegerv(TEX_BOUND, &old);
	BindTexture(TEX2D, tex);
	UseProgram(prog);
	Begin(STRIP);
	for (int i = 0; i < 4; i++) {
		TexCoord2f((float)(i & 1), (float)(i >> 1));
		Vertex2f((float)(i & 1) * 2 - 1, (float)(i >> 1) * 2 - 1);
	}
	End();
	BindTexture(TEX2D, (unsigned)old);
	ActiveTexture((unsigned)unit);
	state_game(&s);
}

/* One draw call for all of them: a clear for each would be shorter, but is slow on tiled GPUs. */
int scale_draw(const struct pace_rect *r, int n, int w, int h)
{
	static unsigned flat;
	static int failed;
	struct state s;
	if (failed || (!flat && ((!Vertex3f && !load_gl()) || !(flat = program(
		"varying float c;\nvoid main() { c = gl_Vertex.z; gl_Position = vec4(gl_Vertex.xy, 0.0, 1.0); }\n",
		"varying float c;\nvoid main() { gl_FragColor = vec4(mix(vec3(0.05, 0.07, 0.12), vec3(1.0), c), 1.0); }\n"))))) {
		failed = 1;
		return 0;
	}
	state_ours(&s, w, h);
	UseProgram(flat);
	Begin(TRIANGLES);
	for (int i = 0; i < n; i++) {
		static const unsigned char corner[6] = { 0, 1, 2, 2, 1, 3 };
		for (int k = 0; k < 6; k++) {
			int x = r[i].x + (corner[k] & 1 ? r[i].w : 0), y = r[i].y + (corner[k] & 2 ? r[i].h : 0);
			Vertex3f(2 * (float)x / (float)w - 1, 1 - 2 * (float)y / (float)h, (float)r[i].white);
		}
	}
	End();
	state_game(&s);
	return 1;
}

void scale_after_swap(void)
{
	if (fbo) BindFramebuffer(FB, bound ? bound : fbo);
}
#endif
