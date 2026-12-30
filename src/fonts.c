/*
 * Bitmap fonts: read when they are used, and their pages when they are drawn. This saves start time and memory: a device
 * with 1 GB cannot hold all pages of the Korean fonts.
 *
 * The languages with letters of their own have 23 bitmap fonts each, 287 MB in resource.dat. At every start, and when the
 * language changes, the game reads all of them and gives each to its font loader. That looks at the name first, takes the fonts of
 * the chosen language and two of each other one, for the names in the language menu, and turns every page into a texture at once.
 *
 * Here instead:
 * - The read before the loader only makes the buffer. The loader's first call after its decision, a comparison of the name, looks
 *   at the start of the file, and the function that makes the font only notes where it is.
 * - The game gets every font from one function, by its number. The first time it asks for a font, its tables and the heads of its
 *   pages are read and the font is made.
 * - The function that makes a page's texture only takes a name for it and notes where the page is in the file. The first
 *   glBindTexture with that name reads the page and lets the game's own function make the texture.
 * - The file holds only alpha, but the game makes 2 bytes per pixel of it, with a brightness that is always 255. Only alpha is given
 *   to the driver, which is told to read red, green and blue as 1, so the game's shaders see the same. That needs OpenGL ES 3.0 or
 *   OpenGL 3.3 below; where the driver refuses, the pages stay as the game makes them.
 * - Where the device has little memory, the pages that were not drawn for longest are given up above a limit: their texture becomes
 *   one pixel, keeps its name, and the next glBindTexture reads the page again.
 *
 * The addresses belong to Steam's macOS build 1.2.93. In another version nothing is changed. ITB_FONT_LOG=1 prints every 5 s how
 * much the pages take. Everything here runs on the main thread, the only one that loads fonts and draws.
 */
#define _GNU_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "fonts.h"
#include "pace.h"

static uint32_t be32(const void *p) { uint32_t v; memcpy(&v, p, 4); return __builtin_bswap32(v); }
static uint16_t be16(const void *p) { uint16_t v; memcpy(&v, p, 2); return __builtin_bswap16(v); }

/* The font file: "FONT", version 2, ..., at 16 the place of the page table, at 20 the number of pages. The table has 12 bytes per page:
 * place, size, 1. The pages come last. A page: "TEX\n", version 2, format (0x40: only alpha), ..., at 8 width, at 10 height, 32 bytes in all. */
enum { FONT_HEAD = 24, PAGE_ENTRY = 12, PAGE_HEAD = 32 };

/* What must be read before the loader runs: the part before the first page, then PAGE_HEAD bytes of each page. 0: read the whole file.
 * head has the first n bytes of a file of size bytes. */
static int font_front(const uint8_t *head, int n, int size)
{
	if (n < FONT_HEAD || memcmp(head, "FONT\2", 5)) return 0;
	uint32_t table = be32(head + 16), pages = be32(head + 20), front = (uint32_t)size;
	if (!pages || pages > 1024 || table < FONT_HEAD || table > (uint32_t)n || table + pages * PAGE_ENTRY > (uint32_t)n) return 0;
	for (uint32_t i = 0; i < pages; i++) {
		uint32_t at = be32(head + table + i * PAGE_ENTRY), len = be32(head + table + i * PAGE_ENTRY + 4);
		if (at < table + pages * PAGE_ENTRY || at > (uint32_t)size || len < PAGE_HEAD || len > (uint32_t)size - at) return 0;
		if (at < front) front = at;
	}
	return (int)front;
}
/* 1 if this page can wait: its size is known from its head. */
static int page_size(const uint8_t *head, int len, int *w, int *h)
{
	if (len < PAGE_HEAD || memcmp(head, "TEX\n\2\x40", 6)) return 0;
	*w = be16(head + 8); *h = be16(head + 10);
	return *w > 0 && *h > 0 && *w <= 4096 && *h <= 4096;
}
/* Pairs of brightness and alpha become alpha only, in place. 0: a brightness is not 255, nothing is changed. */
static int alpha_only(uint8_t *p, int n)
{
	uint8_t all = 255;
	for (int i = 0; i < n; i++) all &= p[2 * i];
	if (all != 255) return 0;
	for (int i = 0; i < n; i++) p[i] = p[2 * i + 1];
	return 1;
}

/* A page that waits in the file (mem 0) or is a texture of mem bytes, last drawn at time used, in ms. */
struct page { int at, len, smooth; uint64_t bytes; uint32_t mem, used; };
/* Which of these pages to give up: the one not drawn for longest, if that is at least idle ms ago. -1: none. */
static int oldest_page(struct page *const *p, int n, uint32_t now, uint32_t idle)
{
	int found = -1;
	for (int i = 0; i < n; i++) {
		uint32_t age = now - p[i]->used;
		if (age >= idle) { idle = age; found = i; }
	}
	return found;
}

#ifndef FONTS_TEST

struct texture { uint32_t name; int w, h; uint64_t bytes; };
typedef void *new_array(size_t);
typedef int read_archive(int, void *, int);
typedef int compare_name(const void *, const char *);
typedef int load_font(void *, char *, int, const void *);
typedef int load_page(struct texture *, const void *, int, int);
typedef void count_bytes(uint64_t);
typedef void make_font(char *, const void *, const char *, int, const void *, int);
typedef char *get_font(void *, int, int);
typedef void clear_font(char *);
#define NEW_ARRAY    ((new_array *)0x10042f6a8)
#define READ_ARCHIVE ((read_archive *)0x1001c65f8)
#define COMPARE_NAME ((compare_name *)0x10042f2a0)
#define LOAD_FONT    ((load_font *)0x1002e9f08)
#define LOAD_PAGE    ((load_page *)0x10001ad30)
#define MAKE_FONT    ((make_font *)0x10001b814)
#define GET_FONT     ((get_font *)0x1002ed790)
#define CLEAR_FONT   ((clear_font *)0x1001aba5c)
#define ADD_BYTES    ((count_bytes *)0x1002e9d7c) /* the game's count of its texture memory */
#define SUB_BYTES    ((count_bytes *)0x1002e9d90)
#define ARCHIVE_POS  (*(int *)0x10055cf84)        /* the game's own count of its place in resource.dat */

/* The font between the game's read and the end of its loader. */
static struct { int file, size, at, part; char *buf; } font; /* part: the pages are not read, only their heads */
static int data = -1; /* resource.dat, opened a second time */

static int read_at(void *to, int n, int64_t at)
{
	for (int got = 0; got < n;) {
		ssize_t r = pread(data, (char *)to + got, (size_t)(n - got), at + got);
		if (r <= 0) return 0;
		got += (int)r;
	}
	return 1;
}
/* What must be read of the font before it is made, 0: all. The start of the file is in head then. */
static int read_head(uint8_t head[4096])
{
	int n = font.size < 4096 ? font.size : 4096;
	if (data < 0) {
		char path[4096];
		const char *dir = getenv("ITB_RESOURCES");
		snprintf(path, sizeof path, "%s/resource.dat", dir ? dir : ".");
		if ((data = open(path, O_RDONLY | O_CLOEXEC)) < 0) return 0;
	}
	return read_at(head, n, font.at) ? font_front(head, n, font.size) : 0;
}
static int read_tables(void)
{
	uint8_t head[4096];
	int front = read_head(head);
	if (!front || !read_at(font.buf, front, font.at)) return 0;
	uint32_t table = be32(head + 16), pages = be32(head + 20);
	for (uint32_t i = 0; i < pages; i++) {
		uint32_t at = be32(head + table + i * PAGE_ENTRY);
		if (!read_at(font.buf + at, PAGE_HEAD, (int64_t)font.at + at)) return 0;
	}
	return 1;
}

static void *font_buffer(int file, int size, int zero)
{
	font.file = file; font.size = size; font.at = ARCHIVE_POS; font.part = 0;
	font.buf = NEW_ARRAY((size_t)size + (size_t)zero);
	if (zero) font.buf[size] = 0;
	ARCHIVE_POS += size;
	return font.buf;
}
static int font_is_used(const void *name, const char *with)
{
	/* The archive still stands at the font: the game goes to the start of every entry by itself. */
	uint8_t head[4096];
	if (font.buf && !font.part && (font.part = read_head(head) != 0)) memcpy(font.buf, head, FONT_HEAD);
	if (font.buf && !font.part) {
		READ_ARCHIVE(font.file, font.buf, font.size);
		font.buf = NULL;
	}
	return COMPARE_NAME(name, with);
}
static int font_load(void *fonts, char *buf, int size, const void *name)
{
	int r = LOAD_FONT(fonts, buf, size, name);
	font.buf = NULL; /* the game frees it now, and the loader has a third caller with data of its own */
	return r;
}

/* ---- fonts the game has not asked for ---- */

enum { FONT_SIZE = 0x18, FONT_SPACE = 0x1c, FONT_MODE = 0xb8 }; /* in the game's font; the loader sets the last two itself after some fonts */

static struct unmade { char *font; struct { char *text; uint64_t len, room; } name; int at, size, smooth; const void *letters; } unmade[128];
static int n_unmade;

static struct unmade *find_unmade(const char *f)
{
	for (int i = 0; i < n_unmade; i++) if (unmade[i].font == f) return &unmade[i];
	return NULL;
}
static void drop_unmade(const char *f)
{
	struct unmade *u = find_unmade(f);
	if (!u) return;
	free(u->name.text);
	*u = unmade[--n_unmade];
}
static void font_clear(char *f) { drop_unmade(f); CLEAR_FONT(f); }
static void font_make(char *f, const void *name, const char *buf, int size, const void *letters, int smooth)
{
	const struct { const char *text; uint64_t len; } *n = name; /* a std::string: the last byte is the length, or negative, and then this */
	int8_t len = ((const int8_t *)name)[23];
	const char *text = len < 0 ? n->text : name;
	size_t bytes = len < 0 ? (size_t)n->len : (size_t)len;
	char *copy;
	drop_unmade(f);
	if (!font.buf || buf != font.buf) { MAKE_FONT(f, name, buf, size, letters, smooth); return; }
	if (n_unmade == sizeof unmade / sizeof *unmade || !(copy = malloc(bytes + 1))) {
		if (read_tables()) MAKE_FONT(f, name, buf, size, letters, smooth);
		return;
	}
	memcpy(copy, text, bytes); copy[bytes] = 0;
	CLEAR_FONT(f);
	/* The game compares the size before it takes a font. */
	*(float *)(void *)(f + FONT_SIZE) = (uint8_t)buf[5];
	*(float *)(void *)(f + FONT_SPACE) = (uint8_t)buf[6];
	unmade[n_unmade++] = (struct unmade){ f, { copy, bytes, (bytes + 1) | 1ull << 63 }, font.at, size, smooth, letters };
}
static double ms(void)
{
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (double)t.tv_sec * 1e3 + (double)t.tv_nsec / 1e6;
}
static char *font_get(void *fonts, int number, int language)
{
	char *f = GET_FONT(fonts, number, language);
	struct unmade *found = find_unmade(f), u;
	if (!found) return f;
	u = *found;
	*found = unmade[--n_unmade];
	__typeof__(font) loading = font;
	float space = *(float *)(void *)(f + FONT_SPACE);
	int mode = *(int *)(void *)(f + FONT_MODE);
	double t = ms();
	font.at = u.at; font.size = u.size; font.part = 1;
	if ((font.buf = malloc((size_t)u.size)) && read_tables()) {
		MAKE_FONT(f, &u.name, font.buf, u.size, u.letters, u.smooth);
		*(float *)(void *)(f + FONT_SPACE) = space;
		*(int *)(void *)(f + FONT_MODE) = mode;
	} else dprintf(2, "itb_fonts: %s was not read: %m\n", u.name.text);
	if (getenv("ITB_FONT_LOG")) dprintf(2, "itb_fonts: %s made in %.1f ms, %d not made\n", u.name.text, ms() - t, n_unmade);
	free(font.buf); free(u.name.text);
	font = loading;
	return f;
}

/* ---- pages ---- */

enum { LIMIT_MB = 16 };
enum { NAMES = 65536, SHOWN = 1024, IDLE = 3000 };
static struct page *pages[NAMES]; /* by texture name */
static struct page *shown[SHOWN]; /* those that are textures now */
static uint32_t shown_name[SHOWN];
static int n_shown;
static uint32_t shown_mem, limit, now, upload; /* bytes, bytes, ms, bytes of the last upload */
static int logging, n_loads;
static double slowest;
static uint32_t next_name; /* for the texture that the game's function makes now */
static int in_page;        /* the game's function runs for a font page */

static void (*real_gen)(int, uint32_t *), (*real_bind)(uint32_t, uint32_t), (*real_delete)(int, const uint32_t *);
static void (*real_image)(uint32_t, int, int, int, int, int, uint32_t, uint32_t, const void *);
static void (*real_get)(uint32_t, int *);
static void gl_functions(void)
{
	if (real_bind) return;
	*(void **)&real_gen = pace_next_symbol("glGenTextures");
	*(void **)&real_delete = pace_next_symbol("glDeleteTextures");
	*(void **)&real_image = pace_next_symbol("glTexImage2D");
	*(void **)&real_get = pace_next_symbol("glGetIntegerv");
	*(void **)&real_bind = pace_next_symbol("glBindTexture");
}

static void not_shown(int i)
{
	shown_mem -= shown[i]->mem;
	shown[i]->mem = 0;
	shown[i] = shown[--n_shown];
	shown_name[i] = shown_name[n_shown];
}
static void forget_page(uint32_t name)
{
	for (int i = 0; i < n_shown; i++) if (shown_name[i] == name) { not_shown(i); break; }
	free(pages[name]);
	pages[name] = NULL;
}

static int font_page(struct texture *t, const char *head, int len, int smooth)
{
	int w, h;
	struct page *p;
	if (!font.buf || !font.part || head < font.buf || head + len > font.buf + font.size) return LOAD_PAGE(t, head, len, smooth);
	int64_t at = (int64_t)font.at + (head - font.buf);
	uint32_t name = 0;
	if (page_size((const uint8_t *)head, len, &w, &h)) { gl_functions(); real_gen(1, &name); }
	if (!name || name >= NAMES || !(p = malloc(sizeof *p))) { /* cannot wait: read it now */
		if (name) real_delete(1, &name);
		return read_at((char *)head, len, at) && LOAD_PAGE(t, head, len, smooth);
	}
	*p = (struct page){ (int)at, len, smooth, (uint64_t)w * (uint64_t)h * 2, 0, 0 };
	forget_page(name);
	pages[name] = p;
	*t = (struct texture){ name, w, h, p->bytes };
	ADD_BYTES(p->bytes);
	return 1;
}
static void show_page(uint32_t name)
{
	struct page *p = pages[name];
	struct texture t;
	double t0 = logging ? ms() : 0;
	void *buf = malloc((size_t)p->len);
	upload = 0;
	if (buf && read_at(buf, p->len, p->at)) {
		next_name = name; in_page = 1;
		if (LOAD_PAGE(&t, buf, p->len, p->smooth)) SUB_BYTES(p->bytes); /* counted twice */
		next_name = 0; in_page = 0;
	} else dprintf(2, "itb_fonts: a font page was not read: %m\n");
	free(buf);
	if (!upload || n_shown == SHOWN) { free(p); pages[name] = NULL; return; } /* no second try, or it stays for good */
	p->mem = upload; shown_mem += upload;
	shown_name[n_shown] = name; shown[n_shown++] = p;
	if (logging) { double d = ms() - t0; n_loads++; if (d > slowest) slowest = d; }
}
/* After each frame, when nothing is being drawn. A few at a time: many at once could be seen. */
void fonts_frame(void)
{
	enum { TEXTURE_2D = 0x0DE1, BINDING_2D = 0x8069, ALPHA = 0x1906, UNSIGNED_BYTE = 0x1401 };
	static uint32_t told;
	if (!limit && !logging) return;
	now = (uint32_t)(int64_t)ms();
	for (int k = 0, i; limit && k < 4 && shown_mem > limit && (i = oldest_page(shown, n_shown, now, IDLE)) >= 0; k++) {
		int bound = 0;
		real_get(BINDING_2D, &bound);
		real_bind(TEXTURE_2D, shown_name[i]);
		real_image(TEXTURE_2D, 0, ALPHA, 1, 1, 0, ALPHA, UNSIGNED_BYTE, "\0\0\0");
		real_bind(TEXTURE_2D, (uint32_t)bound);
		not_shown(i);
	}
	if (!logging || now - told < 5000) return;
	uint32_t in[3] = { 0, 0, 0 };
	for (int i = 0; i < n_shown; i++)
		for (int k = 0; k < 3; k++) if (now - shown[i]->used < (uint32_t[]){ 1000, 5000, 30000 }[k]) in[k] += shown[i]->mem;
	dprintf(2, "itb_fonts: %.1f MB in %d pages; drawn in the last 1, 5, 30 s: %.1f, %.1f, %.1f MB; %d read, slowest %.1f ms\n", shown_mem / 1048576.0,
	        n_shown, in[0] / 1048576.0, in[1] / 1048576.0, in[2] / 1048576.0, n_loads, slowest);
	told = now; n_loads = 0; slowest = 0;
}

/* The bound texture gives 1 for red, green and blue. 0: the driver cannot do that. */
static int white(void)
{
	enum { TEXTURE_2D = 0x0DE1, SWIZZLE_R = 0x8E42, ONE = 1 };
	static void (*parameter)(uint32_t, uint32_t, int);
	static uint32_t (*error)(void);
	static int can = -1;
	if (!can) return 0;
	if (can < 0) {
		*(void **)&parameter = pace_next_symbol("glTexParameteri");
		*(void **)&error = pace_next_symbol("glGetError");
		can = parameter && error;
		if (!can) return 0;
		for (int i = 0; i < 16 && error(); i++) { } /* older errors */
		parameter(TEXTURE_2D, SWIZZLE_R, ONE);
		can = !error();
		dprintf(2, "itb_fonts: %d byte per pixel\n", can ? 1 : 2);
		if (!can) return 0;
	}
	for (int i = 0; i < 3; i++) parameter(TEXTURE_2D, SWIZZLE_R + (uint32_t)i, ONE);
	return 1;
}
void glTexImage2D(uint32_t target, int level, int inside, int w, int h, int border, uint32_t format, uint32_t type, const void *data)
{
	enum { ALPHA = 0x1906, LUMINANCE_ALPHA = 0x190A, UNSIGNED_BYTE = 0x1401 };
	gl_functions();
	/* Rows start at multiples of 4 bytes. The pixels are in a buffer of the game's function, which frees it next. */
	if (in_page && format == LUMINANCE_ALPHA && type == UNSIGNED_BYTE && data && w % 4 == 0 && white() && alpha_only((uint8_t *)(uintptr_t)data, w * h))
		inside = (int)(format = ALPHA);
	if (in_page) upload += (uint32_t)(w * h) * (format == ALPHA ? 1 : 2);
	real_image(target, level, inside, w, h, border, format, type, data);
}
void glGenTextures(int n, uint32_t *names)
{
	gl_functions();
	if (next_name && n == 1) { *names = next_name; next_name = 0; return; }
	real_gen(n, names);
}
void glBindTexture(uint32_t target, uint32_t name)
{
	gl_functions();
	if (!in_page && name < NAMES && pages[name]) { /* in_page: the game's function binds the page that is being read */
		if (!pages[name]->mem) show_page(name);
		if (pages[name]) pages[name]->used = now;
	}
	real_bind(target, name);
}
void glDeleteTextures(int n, const uint32_t *names)
{
	gl_functions();
	for (int i = 0; i < n; i++) if (names[i] < NAMES && pages[names[i]]) forget_page(names[i]);
	real_delete(n, names);
}

/* Only below 1.5 GB of memory: elsewhere pages may stay. */
static uint32_t pick_limit(void)
{
	return (uint64_t)sysconf(_SC_PHYS_PAGES) * (uint64_t)sysconf(_SC_PAGESIZE) < 1536ull << 20 ? LIMIT_MB << 20 : 0;
}
void fonts_init(void)
{
	static const struct call calls[] = {
		{ 0x10025b2f0, 0x97fdb83e, (void *)font_buffer }, /* at the start */
		{ 0x10025b334, 0x94023af5, (void *)font_load },
		{ 0x10025ae84, 0x97fdb959, (void *)font_buffer }, /* another language */
		{ 0x10025aec8, 0x94023c10, (void *)font_load },
		{ 0x1002eab98, 0x940511c2, (void *)font_is_used },
		{ 0x10001be0c, 0x97fffbc9, (void *)font_page },
		{ 0x1001ab588, 0x94000135, (void *)font_clear }, /* a font from a vector file */
		{ 0x1002ed56c, 0x97faf93c, (void *)font_clear }, /* another language */
		{ 0x1002ebab0, 0x97f4bf59, (void *)font_make }, { 0x1002ebbbc, 0x97f4bf16, (void *)font_make },
		{ 0x1002ebd28, 0x97f4bebb, (void *)font_make }, { 0x1002ebda4, 0x97f4be9c, (void *)font_make },
		{ 0x1002ebe2c, 0x97f4be7a, (void *)font_make }, { 0x1002ebea8, 0x97f4be5b, (void *)font_make },
		{ 0x1002ebfb0, 0x97f4be19, (void *)font_make }, { 0x1002ec11c, 0x97f4bdbe, (void *)font_make },
		{ 0x1002ec198, 0x97f4bd9f, (void *)font_make }, { 0x1002ec220, 0x97f4bd7d, (void *)font_make },
		{ 0x1002ec29c, 0x97f4bd5e, (void *)font_make }, { 0x1002ec4d0, 0x97f4bcd1, (void *)font_make },
		{ 0x1002ec54c, 0x97f4bcb2, (void *)font_make }, { 0x1002ec5d4, 0x97f4bc90, (void *)font_make },
		{ 0x1002ec650, 0x97f4bc71, (void *)font_make }, { 0x1002ec884, 0x97f4bbe4, (void *)font_make },
		{ 0x1002ec900, 0x97f4bbc5, (void *)font_make }, { 0x1002ec94c, 0x97f4bbb2, (void *)font_make },
		{ 0x1002eca04, 0x97f4bb84, (void *)font_make }, { 0x1002ecc24, 0x97f4bafc, (void *)font_make },
		{ 0x1002ecca0, 0x97f4badd, (void *)font_make }, { 0x1002eccec, 0x97f4baca, (void *)font_make },
		{ 0x1002ecdb8, 0x97f4ba97, (void *)font_make }, { 0x1002ecfd8, 0x97f4ba0f, (void *)font_make },
		{ 0x1002ed054, 0x97f4b9f0, (void *)font_make }, { 0x1002ed0a0, 0x97f4b9dd, (void *)font_make },
		{ 0x1001aae54, 0x94050a4f, (void *)font_get }, { 0x1001abba0, 0x940506fc, (void *)font_get },
		{ 0x1001ac9bc, 0x94050375, (void *)font_get }, { 0x1001acda4, 0x9405027b, (void *)font_get },
		{ 0x1001aced4, 0x9405022f, (void *)font_get }, { 0x1001ad234, 0x94050157, (void *)font_get },
		{ 0x1001ad38c, 0x94050101, (void *)font_get }, { 0x1001ad588, 0x94050082, (void *)font_get },
		{ 0x1001ad6d8, 0x9405002e, (void *)font_get }, { 0x1001ad744, 0x94050013, (void *)font_get },
		{ 0x1001addf8, 0x9404fe66, (void *)font_get }, { 0x1001cc010, 0x940485e0, (void *)font_get },
	};
	limit = pick_limit();
	logging = getenv("ITB_FONT_LOG") != NULL;
	if (!redirect(calls, sizeof calls / sizeof *calls)) dprintf(2, "itb_fonts: other game version, all fonts are read at the start\n");
}
#endif
