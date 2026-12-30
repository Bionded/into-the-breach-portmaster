/* Checks which buttons the game gets: gcc -Wall -Wextra -DINPUT_TEST -DSETTINGS_TEST -o input_test input_test.c ../settings.c && ./input_test */
#include <stdio.h>
#include <stdlib.h>
#include "../input.c"
static int bad, stick_click;
static int has_stick_click(int pad) { return pad == 7 && stick_click; }
static void is(const char *what, const char *in, const char *want) /* the buttons by letter, in SDL's order */
{
	static const char name[] = "abxy-g-lrLRudws"; /* - select, g menu, - start, l and r the sticks' clicks, L and R the shoulders */
	char got[32] = "";
	int same = 1;
	for (int i = 0; in[i]; i++) {
		struct button_event e[2] = { { BUTTON_DOWN, 1, 7, 0 }, { BUTTON_UP, 2, 7, 0 } };
		for (int j = 0; name[j]; j++) if (name[j] == in[i]) e[0].button = e[1].button = (uint8_t)j;
		input_event(&e[0]); input_event(&e[1]);
		same &= e[0].button == e[1].button && e[0].type == BUTTON_DOWN && e[1].type == BUTTON_UP && e[0].pad == 7;
		got[i] = name[e[0].button]; got[i + 1] = 0;
	}
	for (int i = 0; in[i] || want[i]; i++) if (got[i] != want[i]) { same = 0; break; }
	printf("%s: %s: %s\n", same ? "ok" : "FAILED", what, got); bad |= !same;
}
int main(void)
{
	settings.sticks = STICKS_ON;
	is("standard: as the firmware has it", "abxyglrLRud", "abxyglrLRud");
	settings.swapped = 1;
	is("swapped: A and B, X and Y", "abxyglrLRud", "bayxglrLRud");
	settings.sticks = STICKS_OFF;
	is("swapped, no sticks: the menu button clicks", "abxyglrLRud", "bayxrlrLRud");
	settings.swapped = 0;
	is("standard, no sticks: the menu button clicks", "abxyglrLRud", "abxyrlrLRud");
	stick_click = 1;
	is("no sticks, but the pad has that click: the menu button stays", "abxyg", "abxyg");
	stick_click = 0;
	settings.sticks = STICKS_AUTO;
	setenv("ANALOG_STICKS", "0", 1); is("none detected", "g", "r");
	setenv("ANALOG_STICKS", "2", 1); is("two detected", "g", "g");
	unsetenv("ANALOG_STICKS"); is("not known: as with sticks", "g", "g");
	settings.swapped = 1; /* a movement of an axis has other things in the button's place */
	struct button_event axis = { 0x650, 1, 7, 0 };
	input_event(&axis);
	if (axis.button != 0) { puts("FAILED: another event was changed"); bad = 1; }
	return bad;
}
