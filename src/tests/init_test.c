/* Checks the start of SDL with an SDL2 that lacks something: gcc -Wall -Wextra -DINIT_TEST -o init_test init_test.c && ./init_test */
#define _GNU_SOURCE
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include "../init.c"
enum { GAME = 0xf231 }; /* what the game asks for */
static uint32_t broken, asked[8];
static int calls, bad;
static const char *message = "";
static int fake_init(uint32_t flags)
{
	if (calls < 8) asked[calls] = flags;
	calls++;
	message = flags & broken & SENSOR ? "SDL not built with sensor support" : flags & broken & HAPTIC ? "no haptic" :
	          flags & broken & AUDIO ? "no sound driver" : flags & broken ? "no video" : "";
	return *message ? -1 : 0;
}
static const char *fake_error(void) { return message; }
static void is(const char *what, uint32_t flags, uint32_t lacks, int result, int n, const uint32_t *want, const char *log)
{
	char got[512] = "";
	int p[2], old = dup(2);
	if (pipe(p)) _exit(2);
	calls = 0; broken = lacks;
	dup2(p[1], 2); close(p[1]);
	int r = init_sdl(fake_init, fake_error, flags);
	dup2(old, 2); close(old);
	if (read(p[0], got, sizeof got - 1) < 0) _exit(2);
	close(p[0]);
	int same = r == result && calls == n && !memcmp(asked, want, (size_t)n * sizeof *want) && !strcmp(got, log);
	printf("%s: %s: %d after %d calls, last %x\n%s", same ? "ok" : "FAILED", what, r, calls, asked[calls - 1], got);
	bad |= !same;
}
#define CALLS(...) (int)(sizeof((uint32_t[]){ __VA_ARGS__ }) / 4), (uint32_t[]){ __VA_ARGS__ }
int main(void)
{
	unsetenv("ITB_SHIM_LOG");
	is("all works: one call, no output", GAME, 0, 0, CALLS(GAME), "");
	is("no sensors: sound stays", GAME, SENSOR, 0, CALLS(GAME, 0x6231), "itb_shim: SDL_Init f231: SDL not built with sensor support\n");
	is("no haptic: sound stays", GAME, HAPTIC, 0, CALLS(GAME, 0x6231), "itb_shim: SDL_Init f231: no haptic\n");
	is("no sensors, no sound driver", GAME, SENSOR | AUDIO, 0, CALLS(GAME, 0x6231, 0x6221),
	   "itb_shim: SDL_Init f231: SDL not built with sensor support\nitb_shim: SDL_Init 6231: no sound driver\n");
	is("no sound driver", GAME, AUDIO, 0, CALLS(GAME, 0x6231, 0x6221), "itb_shim: SDL_Init f231: no sound driver\nitb_shim: SDL_Init 6231: no sound driver\n");
	is("no screen: fails", GAME, 0x20, -1, CALLS(GAME, 0x6231, 0x6221),
	   "itb_shim: SDL_Init f231: no video\nitb_shim: SDL_Init 6231: no video\nitb_shim: SDL_Init 6221: no video\n");
	is("only sound asked for: not the same call twice", 0x30, AUDIO, 0, CALLS(0x30, 0x20), "itb_shim: SDL_Init 30: no sound driver\n");
	is("nothing to leave out", 0x20, 0x20, -1, CALLS(0x20), "itb_shim: SDL_Init 20: no video\n");
	return bad;
}
