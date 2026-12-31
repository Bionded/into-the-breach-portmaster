/*
 * The game asks SDL_Init for every subsystem and stops if that fails. It fails as a whole if one of them does not work:
 * some firmwares build SDL2 without sensors, and there may be no sound driver. The game calls no sensor or haptic
 * function (its option "Rumble" has no SDL call behind it), so these go first. Without sound AudioUnitInitialize takes SDL's dummy driver.
 */
#include <stdio.h>
#include "init.h"

enum { AUDIO = 0x10, HAPTIC = 0x1000, SENSOR = 0x8000 }; /* SDL_INIT_AUDIO, SDL_INIT_HAPTIC, SDL_INIT_SENSOR */

#ifndef INIT_TEST
#include <SDL2/SDL.h>
_Static_assert((int)AUDIO == SDL_INIT_AUDIO && (int)HAPTIC == SDL_INIT_HAPTIC && (int)SENSOR == SDL_INIT_SENSOR, "flags");
#endif

int init_sdl(int (*real)(uint32_t), const char *(*error)(void), uint32_t flags)
{
	static const uint32_t leave_out[] = { SENSOR | HAPTIC, AUDIO };
	for (int i = 0;; i++) {
		int r = real(flags);
		if (!r) return 0;
		dprintf(2, "itb_shim: SDL_Init %x: %s\n", flags, error());
		while (i < 2 && !(flags & leave_out[i])) i++; /* not asked for: the same call again would not help */
		if (i == 2) return r;
		flags &= ~leave_out[i];
	}
}
