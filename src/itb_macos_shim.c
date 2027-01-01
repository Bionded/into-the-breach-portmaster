/*
 * Shim for the macOS arm64 build of Into the Breach under machismo.
 *
 * It is mapped in place of libSystem.B and links to machismo's libsystem_shim.so, so symbols defined here win and
 * everything else falls through. It is also mapped for SDL2, OpenGL, CoreFoundation, CoreAudio, AudioUnit and
 * libsteam_api. No game code is in here.
 *
 * Covers what machismo lacks for this game: Mach semaphores, Darwin mutex types, Apple's stack-passed varargs for
 * open/fcntl/fscanf, the CoreFoundation calls that locate the resource folder, and a default output AudioUnit on top
 * of SDL2 audio. It also changes a few calls of the game in memory: "Continue" keeps the save, and the D-pad moves the
 * pointer on the maps.
 *
 * The debug log (log.h) says what the game asks for, and names its C++ exceptions and Lua errors. ITB_SHIM_LOG=0 turns it off.
 */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <semaphore.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <SDL2/SDL.h>
#include "fonts.h"
#include "init.h"
#include "log.h"
#include "pace.h"
#include "scale.h"
#include "settings.h"
#include "sound.h"

/* ---- libSystem gaps ---- */

/* The same symbol further down: machismo's shim, then glibc. */
static void *next_sym(const char *name)
{
	static void *(*real)(void *, const char *);
	if (!real) real = (void *(*)(void *, const char *))dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.17");
	return real(RTLD_NEXT, name);
}

void *pace_next_symbol(const char *name) { return next_sym(name); }

uintptr_t __stack_chk_guard = 0x00a5c3d2b4960f1eULL;

/* Darwin's character classes. isalpha() and friends are inlined in the game and test
 * these bits at offset 0x3c of _DefaultRuneLocale. machismo's table uses other bits. */
enum { R_A = 0x100, R_C = 0x200, R_D = 0x400, R_G = 0x800, R_L = 0x1000, R_P = 0x2000,
       R_S = 0x4000, R_U = 0x8000, R_X = 0x10000, R_B = 0x20000, R_R = 0x40000 };
struct rune_locale { char head[0x3c]; uint32_t type[256]; int32_t lower[256], upper[256]; char tail[128]; };
struct rune_locale _DefaultRuneLocale;

__attribute__((constructor)) static void init_runes(void)
{
	struct rune_locale *l = &_DefaultRuneLocale;
	memcpy(l->head, "RuneMagA", 8);
	for (int c = 0; c < 256; c++) {
		uint32_t t = 0;
		if (c < 32 || c == 127) t = R_C;
		else if (c < 127) t = R_R | (c == ' ' ? 0 : R_G);
		if (c == ' ' || c == '\t') t |= R_B;
		if (c == ' ' || (c >= 9 && c <= 13)) t |= R_S;
		if (c >= '0' && c <= '9') t |= R_D | R_X | (uint32_t)(c - '0');
		else if ((c | 32) >= 'a' && (c | 32) <= 'z' && c < 128) {
			t |= R_A | (c & 32 ? R_L : R_U);
			if ((c | 32) <= 'f') t |= R_X | (uint32_t)((c | 32) - 'a' + 10);
		} else if (c > 32 && c < 127) t |= R_P;
		l->type[c] = t;
		l->lower[c] = c >= 'A' && c <= 'Z' ? c + 32 : c;
		l->upper[c] = c >= 'a' && c <= 'z' ? c - 32 : c;
	}
}

int __maskrune(int c, unsigned long mask)
{
	return c < 0 || c > 255 ? 0 : (int)(_DefaultRuneLocale.type[c] & mask);
}

int __darwin_check_fd_set_overflow(int fd, const void *set, int unlimited)
{
	(void)set; (void)unlimited;
	return fd >= 0 && fd < 1024;
}

/* Mach semaphores: the port name is an index into a fixed table. */
#define MAX_SEMS 1024
static sem_t *sems[MAX_SEMS];
static struct { unsigned signals, waits; } sem_count[MAX_SEMS];
static __thread uint32_t last_signal; /* the semaphore this thread signalled last */
static pthread_mutex_t sems_lock = PTHREAD_MUTEX_INITIALIZER;

int semaphore_create(uint32_t task, uint32_t *out, int policy, int value)
{
	(void)task; (void)policy;
	int ret = 6; /* KERN_RESOURCE_SHORTAGE */
	pthread_mutex_lock(&sems_lock);
	for (uint32_t i = 1; i < MAX_SEMS; i++) {
		if (sems[i]) continue;
		sems[i] = malloc(sizeof(sem_t));
		sem_init(sems[i], 0, (unsigned)value);
		__atomic_store_n(&sem_count[i].signals, 0, __ATOMIC_SEQ_CST);
		__atomic_store_n(&sem_count[i].waits, 0, __ATOMIC_SEQ_CST);
		*out = i;
		ret = 0;
		break;
	}
	pthread_mutex_unlock(&sems_lock);
	return ret;
}

static sem_t *sem_of(uint32_t s) { return s < MAX_SEMS ? sems[s] : NULL; }

int semaphore_signal(uint32_t s)
{
	sem_t *p = sem_of(s);
	if (!p) return 4;
	__atomic_add_fetch(&sem_count[s].signals, 1, __ATOMIC_SEQ_CST);
	last_signal = s;
	return sem_post(p) == 0 ? 0 : 4;
}

int semaphore_wait(uint32_t s)
{
	sem_t *p = sem_of(s);
	if (!p) return 4;
	__atomic_add_fetch(&sem_count[s].waits, 1, __ATOMIC_SEQ_CST);
	while (sem_wait(p) != 0)
		if (errno != EINTR) return 4;
	return 0;
}

/* Has the thread that waits for s done everything it was signalled for, and waits again? */
static int semaphore_idle(uint32_t s)
{
	return (int)(__atomic_load_n(&sem_count[s].waits, __ATOMIC_SEQ_CST) - __atomic_load_n(&sem_count[s].signals, __ATOMIC_SEQ_CST)) > 0;
}

int semaphore_destroy(uint32_t task, uint32_t s)
{
	(void)task;
	pthread_mutex_lock(&sems_lock);
	sem_t *p = sem_of(s);
	if (p) { sems[s] = NULL; sem_destroy(p); free(p); }
	pthread_mutex_unlock(&sems_lock);
	return p ? 0 : 4;
}

/* Darwin: ERRORCHECK 1, RECURSIVE 2. glibc has them the other way round. */
int itb_mutexattr_settype(pthread_mutexattr_t *a, int t) __asm__("pthread_mutexattr_settype");
int itb_mutexattr_settype(pthread_mutexattr_t *a, int t)
{
	static int (*real)(pthread_mutexattr_t *, int);
	if (!real) {
		real = (int (*)(pthread_mutexattr_t *, int))next_sym("pthread_mutexattr_settype");
	}
	return real(a, t == 2 ? PTHREAD_MUTEX_RECURSIVE : t == 1 ? PTHREAD_MUTEX_ERRORCHECK : PTHREAD_MUTEX_NORMAL);
}

/* Darwin: JOINABLE 1, DETACHED 2. glibc: 0 and 1. */
int itb_attr_setdetachstate(pthread_attr_t *, int) __asm__("pthread_attr_setdetachstate");
int itb_attr_setdetachstate(pthread_attr_t *a, int st)
{
	static int (*real)(pthread_attr_t *, int);
	if (!real) real = (int (*)(pthread_attr_t *, int))next_sym("pthread_attr_setdetachstate");
	return real(a, st == 2 ? PTHREAD_CREATE_DETACHED : PTHREAD_CREATE_JOINABLE);
}

/* Darwin allows stacks from 16 KB, glibc on arm64 wants 128 KB and puts TLS in them. */
int itb_attr_setstacksize(pthread_attr_t *, size_t) __asm__("pthread_attr_setstacksize");
int itb_attr_setstacksize(pthread_attr_t *a, size_t n)
{
	static int (*real)(pthread_attr_t *, size_t);
	if (!real) real = (int (*)(pthread_attr_t *, size_t))next_sym("pthread_attr_setstacksize");
	return real(a, n < 262144 ? 262144 : n);
}

/* Audio threads ask for real-time scheduling with Darwin policy numbers; an
 * unprivileged process cannot have it, so accept and ignore the request. */
int pthread_attr_setschedpolicy(pthread_attr_t *a, int p) { (void)a; (void)p; return 0; }
int pthread_attr_setschedparam(pthread_attr_t *a, const struct sched_param *p) { (void)a; (void)p; return 0; }

typedef void (*throw_fn)(void *, void *, void (*)(void *));
static throw_fn real_throw;
/* With the debug log: name every C++ exception (type_info holds its name at offset 8). */
static void log_throw(void *obj, void *type, void (*dtor)(void *))
{
	static int lines;
	if (lines >= LOG_LINES) real_throw(obj, type, dtor);
	lines++;
	uintptr_t n = ((uintptr_t *)type)[1] & ~(1ULL << 63); /* Apple marks non-unique names */
	fflush(NULL);
	dprintf(2, "itb_shim: throw %s\n", (const char *)n);
	if (strstr((const char *)n, "luabind5error")) {
		/* { vtable, lua_State* }; Lua 5.1: top at 16, TValue 16 bytes, text after a 24-byte TString */
		char *L = ((char **)obj)[1], *top = *(char **)(L + 16);
		if (*(int *)(top - 8) == 4) dprintf(2, "itb_shim: Lua: %s\n", *(char **)(top - 16) + 24);
	}
	real_throw(obj, type, dtor);
}

/* glibc finds RTLD_NEXT by the caller's address, which it does not know for Mach-O
 * code. The game asks for the real __cxa_throw that way. Darwin's RTLD_DEFAULT is -2. */
void *itb_dlsym(void *, const char *) __asm__("dlsym");
void *itb_dlsym(void *h, const char *name)
{
	static void *(*real)(void *, const char *);
	if (!real) real = (void *(*)(void *, const char *))dlvsym(RTLD_NEXT, "dlsym", "GLIBC_2.17");
	/* GLEW looks up the framebuffer calls this way; scale.c has its own. */
	if (!strcmp(name, "glBindFramebuffer") || !strcmp(name, "glBindFramebufferEXT")) return (void *)glBindFramebuffer;
	if (h != (void *)-1L && h != (void *)-2L) return real(h, name);
	void *cxx = dlopen("libc++abi.so.1", RTLD_NOW | RTLD_NOLOAD);
	void *r = cxx ? real(cxx, name) : NULL;
	if (!r) r = real(RTLD_DEFAULT, name);
	if (r && log_on() && strcmp(name, "__cxa_throw") == 0) { real_throw = (throw_fn)r; r = (void *)log_throw; }
	LOG("dlsym(%ld, %s) = %p\n", (long)h, name, r);
	return r;
}

/* The game installs its own crash handler with Darwin's struct layouts and signal
 * numbers. Accept and ignore it: machismo's crash handler already covers us. */
int itb_sigaltstack(const void *, void *) __asm__("sigaltstack");
int itb_sigaltstack(const void *n, void *o) { (void)n; (void)o; return 0; }
int itb_sigaction(int, const void *, void *) __asm__("sigaction");
int itb_sigaction(int sig, const void *n, void *o) { (void)sig; (void)n; (void)o; return 0; }

/* Apple passes all variadic arguments on the stack; move them where the
 * (already Darwin-aware) functions of libsystem_shim.so expect them. */
int itb_open(const char *, int, unsigned long) __asm__("itb_open_impl");
int itb_open(const char *p, int fl, unsigned long mode)
{
	static int (*real)(const char *, int, ...);
	if (!real) real = (int (*)(const char *, int, ...))next_sym("open");
	return real(p, fl, (int)mode);
}
int itb_fcntl(int, int, unsigned long) __asm__("itb_fcntl_impl");
int itb_fcntl(int fd, int cmd, unsigned long arg)
{
	static int (*real)(int, int, ...);
	if (!real) real = (int (*)(int, int, ...))next_sym("fcntl");
	return real(fd, cmd, arg);
}
int itb_fscanf(FILE *, const char *, void *) __asm__("itb_fscanf_impl");
int itb_fscanf(FILE *f, const char *fmt, void *stack)
{
	va_list ap;
	memset(&ap, 0, sizeof ap);
	ap.__stack = stack; /* offsets of 0 make va_arg read from the stack only */
	return vfscanf(f, fmt, ap);
}
__asm__(
	".text\n"
	".global open\n.type open,%function\nopen: ldr x2, [sp]\n b itb_open_impl\n"
	".global fcntl\n.type fcntl,%function\nfcntl: ldr x2, [sp]\n b itb_fcntl_impl\n"
	".global fscanf\n.type fscanf,%function\nfscanf: mov x2, sp\n b itb_fscanf_impl\n");

/* ---- CoreFoundation: only used to locate folders and to name audio devices ---- */

const void *kCFAllocatorDefault = NULL;
static const char *resource_dir(void)
{
	const char *d = getenv("ITB_RESOURCES");
	return d ? d : ".";
}

/* Every CF object is a refless C string that is never freed; the game makes a handful. */
void *CFBundleGetMainBundle(void) { return (void *)"main"; }
void *CFBundleCopyResourcesDirectoryURL(void *b) { (void)b; return (void *)resource_dir(); }
void *CFBundleCopyExecutableURL(void *b) { (void)b; return (void *)resource_dir(); }
void *CFBundleCopyPrivateFrameworksURL(void *b) { (void)b; return (void *)resource_dir(); }
void *CFBundleCreate(void *a, void *url) { (void)a; (void)url; return NULL; }
void *CFStringCreateWithCString(void *a, const char *s, uint32_t enc) { (void)a; (void)enc; return strdup(s); }
void *CFURLCreateWithFileSystemPath(void *a, void *s, long style, uint8_t dir)
{
	(void)a; (void)style; (void)dir;
	return s;
}
void CFRelease(void *o) { (void)o; }
unsigned long CFHash(void *o)
{
	unsigned long h = 5381;
	for (const char *s = o; s && *s; s++) h = h * 33 + (unsigned char)*s;
	return h;
}
uint8_t CFStringGetCString(void *s, char *buf, long n, uint32_t enc)
{
	(void)enc;
	if (!s || n <= 0 || (long)strlen(s) >= n) return 0;
	strcpy(buf, s);
	return 1;
}
uint8_t CFURLGetFileSystemRepresentation(void *url, uint8_t resolve, char *buf, long n)
{
	(void)resolve;
	return url ? CFStringGetCString(url, buf, n, 0) : 0;
}

/* ---- CoreAudio: one stereo output device ---- */

#define FCC(a, b, c, d) ((uint32_t)(a) << 24 | (b) << 16 | (c) << 8 | (d))
#define DEVICE_ID 2u
#define OUT_RATE 48000

struct addr { uint32_t selector, scope, element; };
struct buffer { uint32_t channels, bytes; void *data; };
struct buffer_list { uint32_t count; struct buffer b[1]; };
struct asbd { double rate; uint32_t id, flags, bpp, fpp, bpf, channels, bits, reserved; };

int AudioObjectAddPropertyListener(uint32_t o, const struct addr *a, void *f, void *u) { (void)o; (void)a; (void)f; (void)u; return 0; }
int AudioObjectRemovePropertyListener(uint32_t o, const struct addr *a, void *f, void *u) { (void)o; (void)a; (void)f; (void)u; return 0; }

/* Writes the property to tmp and returns its size, or 0 if unknown. */
static uint32_t property(const struct addr *a, void *tmp)
{
	uint32_t *u = tmp;
	int out = a->scope != FCC('i', 'n', 'p', 't');
	switch (a->selector) {
	case FCC('d', 'e', 'v', '#'):
	case FCC('d', 'O', 'u', 't'):
	case FCC('s', 'O', 'u', 't'): u[0] = DEVICE_ID; return 4;
	case FCC('d', 'I', 'n', ' '): u[0] = 0; return 4;
	case FCC('s', 't', 'm', '#'): u[0] = 3; return out ? 4 : 0;
	case FCC('l', 'i', 'v', 'n'): u[0] = 1; return 4;
	case FCC('n', 's', 'r', 't'): *(double *)tmp = OUT_RATE; return 8;
	case FCC('l', 'n', 'a', 'm'): *(const char **)tmp = "SDL2 output"; return 8;
	case FCC('u', 'i', 'd', ' '): *(const char **)tmp = "sdl2-output"; return 8;
	case FCC('s', 'l', 'a', 'y'): {
		struct buffer_list *l = tmp;
		memset(l, 0, sizeof *l);
		l->count = out ? 1 : 0;
		l->b[0].channels = out ? 2 : 0;
		return sizeof *l;
	}
	}
	return 0;
}

int AudioObjectGetPropertyDataSize(uint32_t o, const struct addr *a, uint32_t qs, const void *q, uint32_t *size)
{
	(void)o; (void)qs; (void)q;
	uint64_t tmp[8];
	*size = property(a, tmp);
	LOG("size obj=%u sel=%08x scope=%08x -> %u\n", o, a->selector, a->scope, *size);
	return 0;
}

int AudioObjectGetPropertyData(uint32_t o, const struct addr *a, uint32_t qs, const void *q, uint32_t *size, void *data)
{
	(void)qs; (void)q;
	uint64_t tmp[8];
	uint32_t n = property(a, tmp);
	LOG("data obj=%u sel=%08x scope=%08x -> %u\n", o, a->selector, a->scope, n);
	if (!n && a->selector != FCC('s', 't', 'm', '#')) return FCC('w', 'h', 'o', '?');
	if (n > *size) n = *size;
	memcpy(data, tmp, n);
	*size = n;
	return 0;
}

/* ---- AudioUnit: the default output unit, played through SDL2 ---- */

typedef int (*render_fn)(void *ref, uint32_t *flags, const void *ts, uint32_t bus, uint32_t frames, struct buffer_list *io);
struct unit { struct sound *out; struct asbd fmt; render_fn render; void *ref; uint32_t mixer; /* wakes FMOD's mixer thread */ };

void *AudioComponentFindNext(void *prev, const void *desc) { (void)desc; return prev ? NULL : (void *)"out"; }

int AudioComponentInstanceNew(void *c, struct unit **out)
{
	(void)c;
	struct unit *u = calloc(1, sizeof *u);
	u->fmt = (struct asbd){ OUT_RATE, FCC('l', 'p', 'c', 'm'), 9, 8, 1, 8, 2, 32, 0 };
	*out = u;
	return 0;
}

int AudioUnitGetProperty(struct unit *u, uint32_t id, uint32_t scope, uint32_t el, void *data, uint32_t *size)
{
	(void)scope; (void)el;
	LOG("unit get %u\n", id);
	if (id != 8 || *size < sizeof u->fmt) return -10879; /* InvalidProperty */
	memcpy(data, &u->fmt, sizeof u->fmt);
	*size = sizeof u->fmt;
	return 0;
}

int AudioUnitSetProperty(struct unit *u, uint32_t id, uint32_t scope, uint32_t el, const void *data, uint32_t size)
{
	(void)el;
	LOG("unit set %u scope %u size %u\n", id, scope, size);
	if (id == 8 && size >= sizeof u->fmt) memcpy(&u->fmt, data, sizeof u->fmt);
	if (id == 23) { u->render = *(render_fn *)data; u->ref = ((void **)data)[1]; }
	return 0;
}

static void fill(void *ref, void *out, int bytes)
{
	struct unit *u = ref;
	struct buffer_list l = { 1, { { u->fmt.channels, (uint32_t)bytes, out } } };
	uint32_t flags = 0;
	uint64_t ts[8] = { 0 };
	memset(out, 0, (size_t)bytes);
	if (!u->render) return;
	last_signal = 0;
	u->render(u->ref, &flags, ts, 0, (uint32_t)bytes / u->fmt.bpf, &l);
	if (last_signal) u->mixer = last_signal;
}
static int mixer_ready(void *ref)
{
	struct unit *u = ref;
	return !u->mixer || semaphore_idle(u->mixer);
}

static struct sound *open_unit(struct unit *u)
{
	u->mixer = 0;
	return sound_open((int)u->fmt.rate, (int)u->fmt.channels, (int)u->fmt.bits, (struct source){ fill, mixer_ready, u });
}

int AudioUnitInitialize(struct unit *u)
{
	if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) u->out = open_unit(u);
	if (!u->out) {
		/* FMOD fails without a device and the game stops. SDL's dummy driver keeps FMOD's clock running. */
		dprintf(2, "itb_shim: no sound: %s\n", SDL_GetError());
		SDL_AudioQuit();
		if (SDL_AudioInit("dummy") == 0) u->out = open_unit(u);
	}
	return u->out ? 0 : -1;
}

int AudioOutputUnitStart(struct unit *u) { sound_pause(u->out, 0); return 0; }
int AudioOutputUnitStop(struct unit *u) { sound_pause(u->out, 1); return 0; }
int AudioUnitUninitialize(struct unit *u) { sound_close(u->out); u->out = NULL; return 0; }
int AudioComponentInstanceDispose(struct unit *u) { (void)u; return 0; } /* FMOD may dispose twice after an error */
int AudioUnitRender(void) { return -1; } /* recording only */

/* ---- Single instructions of the game, changed in memory ---- */

int code_is(uintptr_t at, uint32_t word)
{
	uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE);
	unsigned char in_core;
	/* mincore fails where nothing is mapped */
	return mincore((void *)(at & -page), page, &in_core) == 0 && *(uint32_t *)at == word;
}
int code_set(uintptr_t at, uint32_t word)
{
	uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE);
	void *p = (void *)(at & -page);
	if (*(uint32_t *)at == word) return 1;
	if (mprotect(p, page, PROT_READ | PROT_WRITE | PROT_EXEC)) { dprintf(2, "itb_shim: changing the game's code: %m\n"); return 0; }
	*(uint32_t *)at = word;
	mprotect(p, page, PROT_READ | PROT_EXEC);
	__builtin___clear_cache((char *)at, (char *)at + 4);
	return 1;
}

/* Calls of the game that go to a function of ours instead. All addresses of the game in this library belong to Steam's
 * macOS build 1.2.93. If one of the calls is not there, it is another version and nothing is changed. */
int redirect(const struct call *calls, int n)
{
	uintptr_t page = (uintptr_t)sysconf(_SC_PAGESIZE);
	uint32_t *jump = MAP_FAILED;
	for (int i = 0; i < n; i++)
		if (!code_is(calls[i].at, calls[i].bl)) return 0;
	/* bl reaches 128 MB, our library is further away: jumps in a page near the game. */
	for (uintptr_t a = 0x101000000; a < 0x107000000; a += 0x400000) {
		jump = mmap((void *)a, page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
		if (jump == (void *)a) break;
		if (jump != MAP_FAILED) munmap(jump, page);
		jump = MAP_FAILED;
	}
	if (jump == MAP_FAILED) { dprintf(2, "itb_shim: no room near the game for our calls\n"); return 0; }
	for (int i = 0; i < n; i++) {
		jump[4 * i] = 0x58000050;     /* ldr x16, .+8 */
		jump[4 * i + 1] = 0xd61f0200; /* br x16 */
		memcpy(&jump[4 * i + 2], &calls[i].to, 8);
	}
	mprotect(jump, page, PROT_READ | PROT_EXEC);
	__builtin___clear_cache((char *)jump, (char *)(jump + 4 * n));
	for (int i = 0; i < n; i++)
		if (!code_set(calls[i].at, 0x94000000 | (((uintptr_t)&jump[4 * i] - calls[i].at) >> 2 & 0x3ffffff))) return 0;
	return 1;
}

/* ---- "Continue" keeps the save ----
 * On "Continue" the game deletes saveData.lua and its backup, and writes them again only at the next step: a crash or an
 * empty battery in between loses the run. Here the save becomes saveData.lua.continue instead, and restore_save puts it back
 * at the next start if there is no other. A run that has ended must not come back, so a new game and the end of a run, the
 * other two callers of the game's delete function, delete our file as well. Another thread deletes the files a moment later,
 * so "Continue" only leaves a mark for it. */
static pthread_mutex_t keep_lock = PTHREAD_MUTEX_INITIALIZER;
static int keep_next;
static char kept[4096]; /* our file, "" if there is none */

static int is_save(const char *path)
{
	size_t n = path ? strlen(path) : 0;
	return n > 13 && n + 10 < sizeof kept && !strcmp(path + n - 13, "/saveData.lua");
}
static int real_remove(const char *path)
{
	static int (*real)(const char *);
	if (!real) real = (int (*)(const char *))next_sym("remove");
	return real(path);
}
static int real_rename(const char *from, const char *to)
{
	static int (*real)(const char *, const char *);
	if (!real) real = (int (*)(const char *, const char *))next_sym("rename");
	return real(from, to);
}
static void drop_kept(void)
{
	pthread_mutex_lock(&keep_lock);
	keep_next = 0;
	if (kept[0]) real_remove(kept);
	kept[0] = 0;
	pthread_mutex_unlock(&keep_lock);
}
int itb_remove(const char *) __asm__("remove");
int itb_remove(const char *path)
{
	int r = -1;
	pthread_mutex_lock(&keep_lock);
	if (keep_next && is_save(path)) {
		keep_next = 0;
		snprintf(kept, sizeof kept, "%s.continue", path);
		r = real_rename(path, kept);
		if (r) kept[0] = 0;
	}
	pthread_mutex_unlock(&keep_lock);
	return r ? real_remove(path) : 0;
}
int itb_rename(const char *, const char *) __asm__("rename");
int itb_rename(const char *from, const char *to)
{
	int r = real_rename(from, to);
	if (r == 0 && is_save(from)) drop_kept(); /* the game has saved again and makes that its backup: ours is out of date */
	return r;
}
typedef long delete_save(void *, void *);
static long continue_deletes_save(void *a, void *b)
{
	pthread_mutex_lock(&keep_lock);
	keep_next = 1;
	pthread_mutex_unlock(&keep_lock);
	return ((delete_save *)0x100028a5c)(a, b);
}
static long end_deletes_save(void *a, void *b)
{
	drop_kept();
	return ((delete_save *)0x100028a5c)(a, b);
}
static void patch_continue(void)
{
	static const struct call calls[] = {
		{ 0x100027484, 0x94000576, (void *)continue_deletes_save },
		{ 0x100026c20, 0x9400078f, (void *)end_deletes_save }, /* new game */
		{ 0x100028184, 0x94000236, (void *)end_deletes_save }, /* end of a run */
	};
	if (!redirect(calls, 3)) dprintf(2, "itb_shim: other game version, the save is not kept after Continue\n");
}

/* ---- Island map without a stick: the D-pad moves the pointer (idea: 0xAda.3's port) ----
 * The game asks for its stick through two small functions, and through a third whether a button is the D-pad's. Only the
 * island map's calls are redirected; everywhere else the D-pad stays a D-pad. The setting "sticks" switches it on. */
struct axis { float x, y; };
struct joy { float pad[2], x, y; };

static struct axis dpad(void)
{
	struct axis a = { 0, 0 };
	for (int i = 0; i < SDL_NumJoysticks(); i++) {
		SDL_GameController *c = SDL_GameControllerFromInstanceID(SDL_JoystickGetDeviceInstanceID(i));
		if (!c) continue; /* not opened by the game */
		a.x += (float)(SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) - SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_LEFT));
		a.y += (float)(SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_DOWN) - SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_UP));
	}
	return a;
}
static int map_is_moving(const struct joy *j)
{
	struct axis a = dpad();
	return j->x != 0 || j->y != 0 || a.x != 0 || a.y != 0;
}
static struct axis map_get_axis(const struct joy *j) /* returned in s0 and s1, as the game expects */
{
	struct axis a = dpad();
	return a.x != 0 || a.y != 0 ? a : (struct axis){ j->x, j->y };
}
/* The game opens the explanations of the top bar with the D-pad, which is taken here: L1 and R1 do it instead. */
static int map_is_info_button(int b)
{
	return b == SDL_CONTROLLER_BUTTON_LEFTSHOULDER || b == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;
}

static void patch_map_cursor(void)
{
	static const struct call calls[] = {
		{ 0x10014fb68, 0x9406ce06, (void *)map_is_moving },
		{ 0x10014fb7c, 0x9406ce10, (void *)map_get_axis },
		{ 0x1001eb1d8, 0x94046075, (void *)map_is_info_button },
	};
	/* After map_is_info_button the game looks at the button again, for next and previous. */
	static const struct { uintptr_t at; uint32_t was, is; } words[] = {
		{ 0x1001eb230, 0x71003a7f, 0x7100027f | SDL_CONTROLLER_BUTTON_RIGHTSHOULDER << 10 }, /* cmp w19, #14: next */
		{ 0x1001eb274, 0x7100313f, 0x7100013f | (SDL_CONTROLLER_BUTTON_LEFTSHOULDER & ~1) << 10 }, /* button & ~1 == 12: previous */
	};
	enum { N = sizeof calls / sizeof *calls, W = sizeof words / sizeof *words };
	int same = 1;
	for (int i = 0; i < W; i++) same &= code_is(words[i].at, words[i].was);
	if (!same || !redirect(calls, N)) { dprintf(2, "itb_shim: other game version, the D-pad does not move the pointer on the map\n"); return; }
	for (int i = 0; i < W; i++) code_set(words[i].at, words[i].is);
	dprintf(2, "itb_shim: the D-pad moves the pointer on the map\n");
}

/* ---- Speed of the pointer on the maps ----
 * The game moves the pointer in pixels of its drawing, so an enlarged picture makes it faster on the screen. The call that reads
 * the option "Cursor Sensitivity" is redirected: it comes after dead zone and direction, so those stay as they are. The board's
 * cursor has a call of its own and is not changed. */
static const double ENLARGED_SPEED = 1.25; /* "auto" on an enlarged picture: times the game's own speed across the screen */
static float map_speed;
static float map_sensitivity(const char *options) { return *(const float *)(options + 24) * map_speed; }

static void patch_map_speed(void)
{
	static const struct call calls[] = { { 0x10014fbb0, 0x97fb9992, (void *)map_sensitivity } };
	double enlarged = scale_enlarged(), want = settings.speed ? settings.speed : enlarged > 1 ? ENLARGED_SPEED : 1;
	map_speed = (float)(want / enlarged);
	if (map_speed == 1) return;
	if (!redirect(calls, 1)) dprintf(2, "itb_shim: other game version, the pointer keeps the game's own speed\n");
	else dprintf(2, "itb_shim: pointer on the maps: %.2f times the game's speed on the screen\n", want);
}

/* ---- SDL2: mapped to this library too, everything not defined here is the real SDL2 ---- */

int itb_sdl_init(Uint32) __asm__("SDL_Init");
int itb_sdl_init(Uint32 flags)
{
	static int (*real)(Uint32);
	if (!real) real = (int (*)(Uint32))next_sym("SDL_Init");
	int r = init_sdl(real, SDL_GetError, flags);
	SDL_version v;
	SDL_GetVersion(&v);
	const char *video = SDL_GetCurrentVideoDriver();
	LOG("SDL_Init %x: %d, SDL %d.%d.%d, video driver %s\n", flags, r, v.major, v.minor, v.patch, video ? video : "none");
	return r;
}

/* Before the game's first line: it reads its settings.lua before it opens the window. */
__attribute__((constructor)) static void init_settings(void)
{
	settings_load();
	settings_game();
}

/* ITB_GLES=1: the context behind gl4es must be GLES 2. The game's code is in memory by now and nothing is drawn yet, so
 * this is also the place for all changes to it. */
SDL_Window *itb_create_window(const char *, int, int, int, int, Uint32) __asm__("SDL_CreateWindow");
SDL_Window *itb_create_window(const char *t, int x, int y, int w, int h, Uint32 f)
{
	static SDL_Window *(*real)(const char *, int, int, int, int, Uint32);
	if (!real) real = (SDL_Window *(*)(const char *, int, int, int, int, Uint32))next_sym("SDL_CreateWindow");
	if (getenv("ITB_GLES")) {
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
		SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	}
	LOG("window %dx%d flags %x\n", w, h, f);
	static int patched;
	if (!patched++) {
		if (!settings_has_sticks()) patch_map_cursor();
		patch_continue();
		fonts_init();
		pace_init();
	}
	scale_window(&x, &y, &w, &h, &f);
	if (patched == 1) patch_map_speed(); /* needs the drawing size */
	return real(t, x, y, w, h, f);
}

/* The game enlarges windows below 1024x720; a handheld's screen cannot grow (scale.c). */
void itb_set_window_size(SDL_Window *, int, int) __asm__("SDL_SetWindowSize");
void itb_set_window_size(SDL_Window *win, int w, int h)
{
	static void (*real)(SDL_Window *, int, int);
	if (!real) real = (void (*)(SDL_Window *, int, int))next_sym("SDL_SetWindowSize");
	LOG("set window size %dx%d\n", w, h);
	if (scale_active()) scale_resize_ignored(); else real(win, w, h);
}

/* ITB_FRAMES=<n>: every n frames print the mean and worst frame time, the part spent
 * inside the swap with the frame limit's sleep, and the CPU time of the main thread per frame. */
void itb_swap(SDL_Window *) __asm__("SDL_GL_SwapWindow");
static void swap_scaled(void *w)
{
	static void (*real)(SDL_Window *);
	if (!real) real = (void (*)(SDL_Window *))next_sym("SDL_GL_SwapWindow");
	scale_before_swap();
	pace_draw(w);
	real(w);
	scale_after_swap();
	fonts_frame();
}
void itb_swap(SDL_Window *w)
{
	static int every = -1, n;
	static double last, sum, worst, swap, cpu0;
	struct timespec c;
	if (every < 0) every = getenv("ITB_FRAMES") ? atoi(getenv("ITB_FRAMES")) : 0;
	if (!every) { pace_swap(w, swap_scaled); return; }
	double f = 1000.0 / (double)SDL_GetPerformanceFrequency();
	double t0 = (double)SDL_GetPerformanceCounter() * f;
	pace_swap(w, swap_scaled);
	double t1 = (double)SDL_GetPerformanceCounter() * f;
	if (last > 0) { sum += t1 - last; if (t1 - last > worst) worst = t1 - last; swap += t1 - t0; n++; }
	last = t1;
	if (n < every) return;
	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &c);
	double cpu = (double)c.tv_sec * 1e3 + (double)c.tv_nsec / 1e6;
	dprintf(2, "itb_frames: t=%.0f mean %.1f ms worst %.1f swap %.1f main-thread cpu %.1f\n",
	        t1, sum / n, worst, swap / n, (cpu - cpu0) / n);
	cpu0 = cpu; sum = worst = swap = 0; n = 0;
}

/* ---- Steam: cannot be reached ----
 * SteamAPI_Init answers false, as Valve's own library does without a client.
 * Nothing about ownership is faked. */

int SteamAPI_Init(void) { return 0; }
void SteamAPI_Shutdown(void) {}
void SteamAPI_RunCallbacks(void) {}
void SteamAPI_RegisterCallback(void *c, int id) { (void)c; (void)id; }
void SteamAPI_UnregisterCallback(void *c) { (void)c; }
int SteamAPI_GetHSteamUser(void) { return 0; }
void *SteamInternal_FindOrCreateUserInterface(int u, const char *v) { (void)u; (void)v; return NULL; }
/* p points to { init function, counter, context }. */
void *SteamInternal_ContextInit(void *p)
{
	struct { void (*init)(void *); uintptr_t counter; void *ctx[]; } *c = p;
	if (!c->counter) { c->counter = 1; c->init(c->ctx); }
	return c->ctx;
}
