/* The settings screen without a device: what the buttons do, and whether every text fits at every size.
 * gcc -Wall -Wextra -DSCREEN_TEST -DSCALE_TEST -I<folder of stb_truetype.h> -o screen_test screen_test.c ../settings.c ../scale.c -lm
 * ./screen_test <folder of the fonts> [folder for pictures, or ""] [only this size, 0 to 6: so that parts can run side by side] */
#include "../itb_settings.c"
#include <sys/stat.h>
static int bad;
static void ok(const char *what, int is) { printf("%s: %s\n", is ? "ok" : "FAILED", what); bad |= !is; }
static void reset(int w, int h, const char *system) { settings = (struct settings){ 60, 0, TEXT_AUTO, 0, 7, CONFIRM_AUTO }; screen_init(w, h, system); }
static void keys(const char *s) /* u d l r, a: lower, b: right button */
{
	for (; *s; s++) press(*s == 'u' ? K_UP : *s == 'd' ? K_DOWN : *s == 'l' ? K_LEFT : *s == 'r' ? K_RIGHT : *s == 'a' ? K_LOWER_BUTTON : K_RIGHT_BUTTON);
}
static char *slurp(const char *path)
{
	static char s[8192];
	FILE *f = fopen(path, "rb");
	s[f ? fread(s, 1, sizeof s - 1, f) : 0] = 0;
	if (f) fclose(f);
	return s;
}
static void picture(const char *folder, const char *name)
{
	char path[4096];
	if (!folder) return;
	snprintf(path, sizeof path, "%s/%s-%dx%d.ppm", folder, name, pic.w, pic.h);
	FILE *f = fopen(path, "wb");
	if (!f) return;
	fprintf(f, "P6\n%d %d\n255\n", pic.w, pic.h);
	for (int i = 0; i < pic.w * pic.h; i++) { putc(pic.px[i] >> 16 & 255, f); putc(pic.px[i] >> 8 & 255, f); putc(pic.px[i] & 255, f); }
	fclose(f);
}

int main(int argc, char **argv)
{
	reset(640, 480, "right");
	ok("one press starts, lower button", press(K_LOWER_BUTTON) == 1); ok("one press starts, right button", press(K_RIGHT_BUTTON) == 1);
	ok("nothing changed by that", screen.changed == 0);
	keys("d"); ok("OK button: the pressed one", press(K_RIGHT_BUTTON) == 0 && settings.confirm == CONFIRM_RIGHT);
	keys("a"); ok("OK button: the other one", settings.confirm == CONFIRM_BOTTOM && screen.row == BUTTON);
	keys("db"); ok("then the right one goes back", screen.row == START && settings.fps == 60 && press(K_RIGHT_BUTTON) == 0);
	ok("and the lower one starts", press(K_LOWER_BUTTON) == 1);
	keys("dd"); ok("Start starts anywhere", screen.row == FPS && press(K_START) == 1);
	keys("r"); ok("60, off", settings.fps == 0); keys("r"); ok("off, 30", settings.fps == 30); keys("ll"); ok("30, off, 60", settings.fps == 60);
	keys("d"); ok("frame rate", screen.row == SHOW); keys("d"); ok("no place while it is off", screen.row == SPEED);
	keys("ura"); ok("on, and off with OK", screen.row == SHOW && !settings.show_fps); keys("ad"); ok("its place when on", screen.row == PLACE);
	keys("r"); ok("place: top", settings.fps_position == 8); keys("ll"); ok("place: left", settings.fps_position == 4);
	keys("d"); double lowest = 9; int autos = 0;
	for (int i = 0; i < 12; i++) { keys("r"); autos += !settings.speed; if (settings.speed && settings.speed < lowest) lowest = settings.speed; }
	ok("speed: 0.5 to 3 and automatic", autos == 1 && lowest == 0.5 && settings.speed == 0);
	settings.speed = 1.3; ok("speed 1.3", !strcmp(file_value(SPEED), "1.3")); keys("r"); ok("then 1.5", settings.speed == 1.5);
	settings.speed = 1.3; keys("l"); ok("or 1.25", !strcmp(file_value(SPEED), "1.25")); settings.speed = 3; ok("3", !strcmp(file_value(SPEED), "3"));
	settings.speed = 0.55; ok("0.55", !strcmp(file_value(SPEED), "0.55"));
	keys("d"); ok("640x480: no text size, back at the start", screen.row == START); keys("u"); ok("and up to the last line", screen.row == SPEED);
	reset(1024, 768, "right"); ok("1024x768: no text size", !visible(TEXT) && screen.auto_speed == 1);
	reset(1280, 720, "right"); ok("1280x720: no text size", !visible(TEXT));
	reset(1920, 1080, "bottom"); ok("1920x1080: text size", visible(TEXT) && screen.auto_speed == 1.25);
	keys("ur"); ok("text: normal", screen.row == TEXT && !strcmp(file_value(TEXT), "normal"));

	/* the file */
	char path[] = "/tmp/screen_test.XXXXXX";
	close(mkstemp(path)); setenv("ITB_SETTINGS", path, 1);
	const char *mine = "# mine\nfps = 30 # battery\nother=1\nconfirm_button=right\n";
	FILE *f = fopen(path, "wb"); fputs(mine, f); fclose(f);
	settings_load(); screen_init(640, 480, "bottom");
	ok("the player's values are shown", settings.fps == 30 && settings.confirm == CONFIRM_RIGHT);
	char before[8192]; strcpy(before, slurp(path)); ok("their lines stay", !strncmp(before, mine, strlen(mine)));
	save(); ok("nothing changed: the same file", !strcmp(slurp(path), before));
	keys("ddl"); save(); ok("off, the comment stays", strstr(slurp(path), "# mine\nfps = off # battery\nother=1\nconfirm_button=right\n") != NULL);
	remove(path);

	/* the pictures: every line, every value */
	static const int size[][2] = { { 640, 480 }, { 1024, 768 }, { 1920, 1080 }, { 480, 320 }, { 720, 720 }, { 1280, 720 }, { 960, 544 } };
	if (argc < 2 || !load_fonts(argv[1])) { ok("fonts", 0); return 1; }
	for (unsigned i = 0; i < sizeof size / sizeof *size; i++) {
		char s[64], name[16];
		const char *folder = argc > 2 && *argv[2] ? argv[2] : NULL;
		if (argc > 3 && (unsigned)atoi(argv[3]) != i) continue;
		pic.w = size[i][0]; pic.h = size[i][1]; pic.px = malloc((size_t)pic.w * (size_t)pic.h * 4);
		reset(pic.w, pic.h, "right"); cut_off = 0; draw(); picture(folder, "start");
		for (int all = 0; all < 2; all++) {
			reset(pic.w, pic.h, "right"); settings.show_fps = all; settings.confirm = all ? CONFIRM_BOTTOM : CONFIRM_AUTO;
			for (int r = START; r < ROWS; r++) {
				if (!visible((enum row)r)) continue;
				screen.row = (enum row)r; draw();
				snprintf(name, sizeof name, "%s%d", all ? "all" : "row", r); if (i < 3) picture(folder, name);
				for (int n = 0; n < 13; n++) { change(1); if (r == SHOW) settings.show_fps = 1; draw(); }
				if (r == SHOW) settings.show_fps = all;
			}
		}
		/* the longest message of check_game and language_fallback, with room for a long file name */
		draw_message("The game files are incomplete: libfmodstudio.dylib is missing or damaged, and here is some more text for good measure. Please copy \"Into the Breach.app\" "
			"from Steam's macOS version to ports/intothebreach/gamedata again. If the game does not work, look into the README. Starting anyway."); picture(folder, "message");
		snprintf(s, sizeof s, "%dx%d: every text fits", pic.w, pic.h); ok(s, !cut_off);
		free(pic.px);
	}
	return bad;
}
