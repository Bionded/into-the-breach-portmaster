/*
 * The buttons as the game gets them. It reads buttons only from SDL's events; the pad keeps the firmware's mapping.
 * confirm_button=swapped: A and B change places, and X and Y too.
 * Without sticks there is no right stick to click, and the game needs that click: the menu button does it.
 */
#include <stdint.h>
#include "input.h"
#include "settings.h"

enum { BUTTON_DOWN = 0x651, BUTTON_UP = 0x652 };               /* SDL_CONTROLLERBUTTONDOWN, SDL_CONTROLLERBUTTONUP */
enum { A, B, X, Y, GUIDE = 5, RIGHT_STICK = 8 };              /* SDL_GameControllerButton */
struct button_event { uint32_t type, time; int32_t pad; uint8_t button; }; /* the start of SDL_ControllerButtonEvent */

#ifndef INPUT_TEST
#include <SDL2/SDL.h>
_Static_assert(offsetof(struct button_event, button) == offsetof(SDL_ControllerButtonEvent, button), "button");
_Static_assert(offsetof(struct button_event, pad) == offsetof(SDL_ControllerButtonEvent, which), "which");
_Static_assert((int)BUTTON_DOWN == SDL_CONTROLLERBUTTONDOWN && (int)BUTTON_UP == SDL_CONTROLLERBUTTONUP, "types");
_Static_assert((int)Y == SDL_CONTROLLER_BUTTON_Y && (int)GUIDE == SDL_CONTROLLER_BUTTON_GUIDE && (int)RIGHT_STICK == SDL_CONTROLLER_BUTTON_RIGHTSTICK, "buttons");

static int has_stick_click(int pad)
{
	SDL_GameController *c = SDL_GameControllerFromInstanceID(pad);
	return c && SDL_GameControllerGetBindForButton(c, SDL_CONTROLLER_BUTTON_RIGHTSTICK).bindType != SDL_CONTROLLER_BINDTYPE_NONE;
}
#else
static int has_stick_click(int pad);
#endif

void input_event(void *event)
{
	struct button_event *e = event;
	if (e->type != BUTTON_DOWN && e->type != BUTTON_UP) return;
	if (settings.swapped && e->button <= Y) e->button ^= 1; /* A 0, B 1, X 2, Y 3 */
	if (e->button == GUIDE && !settings_has_sticks() && !has_stick_click(e->pad)) e->button = RIGHT_STICK;
}
