/* All texts of the settings screen, UTF-8. For another language: a second table, and a choice between them in itb_settings.c.
 * The test (tests/screen_test.c) fails if a text does not fit. */
enum {
	T_TITLE, T_SUBTITLE, T_START, T_KEYS, T_AGAIN, T_GO_ON,
	T_ROW, /* the names, in the order of enum row; the first line has its own text above */
	T_HELP = T_ROW + 7, /* the explanations, in the same order */
	T_HELP_START_LOWER = T_HELP + 7, T_HELP_START_RIGHT,
	T_AUTO, T_AUTO_IS, T_LOWER, T_RIGHT_ONE, T_AUTO_LOWER, T_AUTO_RIGHT, T_ON, T_OFF, T_LARGE, T_NORMAL,
	T_PLACE_1, /* as on a number pad: 1 is the bottom left */
	T_COUNT = T_PLACE_1 + 9
};
static const char *const T[T_COUNT] = {
	[T_TITLE] = "Into the Breach",
	[T_SUBTITLE] = "Port settings",
	[T_START] = "Start the game",
	[T_KEYS] = "Up / down: select     Left / right: change     Start: start the game",
	[T_AGAIN] = "Hold R2 while the port starts to open this again",
	[T_GO_ON] = "Press any button to continue",

	[T_ROW] = "", "Confirm button", "Frame limit", "Show FPS", "FPS position", "Pointer speed", "Text size",

	[T_HELP] = "Ready to play. Press the bottom or right button here, or Start at any time.",
	"Press the button you want to use to confirm: bottom or right. The other one will go back.",
	"Frames per second. 30 saves battery and can look steadier. To change it in the game, hold L1 and R1 and press Select.",
	"Shows the frames per second as a small number at the edge of the screen.",
	"Where the number appears. In the corners it can cover the game's buttons or text; on the right it covers the least.",
	"How fast the pointer moves on the maps. 1 is the game's own speed.",
	"Size of text and panels. Large enlarges the image, normal is the game's own size.",
	[T_HELP_START_LOWER] = "Ready to play. Press the bottom button here, or Start at any time.",
	[T_HELP_START_RIGHT] = "Ready to play. Press the right button here, or Start at any time.",

	[T_AUTO] = "Automatic", [T_AUTO_IS] = "Automatic: %s",
	[T_LOWER] = "Bottom", [T_RIGHT_ONE] = "Right", [T_AUTO_LOWER] = "Automatic: bottom", [T_AUTO_RIGHT] = "Automatic: right",
	[T_ON] = "On", [T_OFF] = "Off", [T_LARGE] = "Large", [T_NORMAL] = "Normal",
	[T_PLACE_1] = "Bottom left", "Bottom", "Bottom right", "Left", "", "Right", "Top left", "Top", "Top right",
};
