/* Checks how the settings file is read, completed and changed:
 * gcc -Wall -Wextra -DSETTINGS_TEST -o settings_test settings_test.c && ./settings_test */
#include "../settings.c"
static int bad;
static void is(const char *file, int fps, double speed, enum text_size text, int show)
{
	struct settings s;
	settings_parse(file, &s);
	int ok = s.fps == fps && s.speed > speed - 1e-9 && s.speed < speed + 1e-9 && s.text == text && s.show_fps == show;
	printf("%s: \"%.40s\": %d %.3f %d %d\n", ok ? "ok" : "FAILED", file, s.fps, s.speed, s.text, s.show_fps); bad |= !ok;
}
static void place(const char *file, int want)
{
	struct settings s;
	settings_parse(file, &s);
	printf("%s: \"%.40s\": place %d\n", s.fps_position == want ? "ok" : "FAILED", file, s.fps_position); bad |= s.fps_position != want;
}
static void same(const char *what, char *got, const char *want)
{
	int ok = got && !strcmp(got, want);
	printf("%s: %s\n", ok ? "ok" : "FAILED", what); if (!ok) printf("--- got\n%s--- expected\n%s", got, want);
	bad |= !ok; free(got);
}
int main(void)
{
	is("", 60, 0, TEXT_AUTO, 0);
	is("fps=30\npointer_speed=1.25\ntext=large\n", 30, 1.25, TEXT_LARGE, 0);
	is("fps=off\r\npointer_speed = 1,5\r\ntext=Normal\r\n", 0, 1.5, TEXT_NORMAL, 0);
	is("  text = large # mine\n\tpointer_speed=3", 60, 3, TEXT_LARGE, 0);
	is("pointer_speed=0.5\n", 60, 0.5, TEXT_AUTO, 0);
	is("pointer_speed=0.4\n", 60, 0, TEXT_AUTO, 0); is("pointer_speed=3.1\n", 60, 0, TEXT_AUTO, 0);
	is("pointer_speed=-1\n", 60, 0, TEXT_AUTO, 0); is("pointer_speed=1.2x\n", 60, 0, TEXT_AUTO, 0); is("pointer_speed=nan\n", 60, 0, TEXT_AUTO, 0);
	is("fps=\npointer_speed=\ntext=\n", 60, 0, TEXT_AUTO, 0); is("fps=45\ntext=huge\n", 60, 0, TEXT_AUTO, 0);
	is("#fps=30\n# text=large\ntext_size=large\n", 60, 0, TEXT_AUTO, 0);
	is("show_fps=on\nfps=30\n", 30, 0, TEXT_AUTO, 1); is("show_fps = ON\r\n", 60, 0, TEXT_AUTO, 1); is("show_fps=1", 60, 0, TEXT_AUTO, 1);
	is("show_fps=off\n", 60, 0, TEXT_AUTO, 0); is("show_fps=yes\n", 60, 0, TEXT_AUTO, 0); is("show_fps=\n", 60, 0, TEXT_AUTO, 0);

	for (int i = 1; i <= 9; i++) { char f[32]; snprintf(f, sizeof f, "fps_position=%d\n", i); place(f, i == 5 ? 7 : i); }
	place("", 7); place("fps_position = 3 # mine\r\n", 3); place("#fps_position=3\n", 7); place("fps_position=\n", 7);
	place("fps_position=0\n", 7); place("fps_position=10\n", 7); place("fps_position=33\n", 7); place("fps_position=-1\n", 7); place("fps_position=left\n", 7);
	is("fps_position=9\n", 60, 0, TEXT_AUTO, 0); is("fps=30\nfps_position=9\nshow_fps=on\n", 30, 0, TEXT_AUTO, 1);

	char *all = settings_complete(""), want[4096];
	is(all, 60, 0, TEXT_AUTO, 0); place(all, 7);
	same("a complete file stays", settings_complete(all), all);
	/* files that lack lines */
	snprintf(want, sizeof want, "%s%s%s", known[0].line, known[1].line, known[2].line);
	same("lines missing: show_fps=off and the place are added", settings_complete(want), all);
	snprintf(want, sizeof want, "%s%s%s%s", known[0].line, known[1].line, known[2].line, known[3].line);
	same("lines missing: the place is added", settings_complete(want), all);
	snprintf(want, sizeof want, "%s%s%s%s%s", known[0].line, known[1].line, known[2].line, known[3].line, known[4].line);
	same("lines missing: confirm_button is added", settings_complete(want), all);
	snprintf(want, sizeof want, "%s%s%s%s%s%s", known[0].line, known[1].line, known[2].line, known[3].line, known[4].line, known[5].line);
	same("lines missing: sticks is added", settings_complete(want), all);
	snprintf(want, sizeof want, "confirm_button=swapped\n%s%s%s%s%s%s%s", known[0].line, known[1].line, known[2].line, known[3].line, known[4].line, known[6].line, known[7].line);
	same("own confirm_button stays", settings_complete(want), want);
	same("lines missing: show_fps=on stays", settings_complete("fps=30\npointer_speed=2\ntext=large\nshow_fps=on\n"),
	     strcat(strcat(strcat(strcat(strcpy(want, "fps=30\npointer_speed=2\ntext=large\nshow_fps=on\n"), known[4].line), known[5].line), known[6].line), known[7].line));
	/* a file with only the first line */
	const char *own = "# Frames per second: 30 (saves battery), 60 or off. In the game: hold L1 and R1 and press Select.\nfps=30\n";
	snprintf(want, sizeof want, "%s%s%s%s%s%s%s%s", own, known[1].line, known[2].line, known[3].line, known[4].line, known[5].line, known[6].line, known[7].line);
	same("lines missing: they are added, own fps stays", settings_complete(own), want);
	is(want, 30, 0, TEXT_AUTO, 0);
	snprintf(want, sizeof want, "fps=off\n%s%s%s%s%s%s%s", known[1].line, known[2].line, known[3].line, known[4].line, known[5].line, known[6].line, known[7].line);
	same("no line end at the end", settings_complete("fps=off"), want);
	same("fps: the rest stays", settings_with("# mine\nfps=60\n\ntext=large\n#end", "fps", "off"), "# mine\nfps=off\n\ntext=large\n#end");
	same("fps: Windows line ends", settings_with("text=large\r\nfps=60\r\nx\r\n", "fps", "30"), "text=large\r\nfps=30\r\nx\r\n");
	same("fps: twice", settings_with("fps=60\na\nfps=off\n", "fps", "30"), "fps=30\na\nfps=30\n");
	same("fps: missing", settings_with("text=auto", "fps", "30"), "text=auto\nfps=30\n");
	same("fps: empty file", settings_with("", "fps", "60"), "fps=60\n");
	same("comment and spaces of the line stay", settings_with("\tpointer_speed = 1,5 # mine\r\nshow_fps=off#x", "pointer_speed", "0.75"), "\tpointer_speed = 0.75 # mine\r\nshow_fps=off#x");
	same("the last line has no end", settings_with("show_fps=off", "show_fps", "on"), "show_fps=on");
	same("no value", settings_with("text=\nfps=30\n", "text", "large"), "text=large\nfps=30\n");
	same("a similar name and a comment stay", settings_with("#text=auto\ntext_x=1\ntext=auto\n", "text", "normal"), "#text=auto\ntext_x=1\ntext=normal\n");
	struct settings c;
	settings_parse("confirm_button = Swapped # x\n", &c); bad |= !c.swapped;
	static const char *const standard[] = { "standard", "auto", "bottom", "right", "left", "", "swappedx" };
	for (int i = 0; i < 7; i++) { snprintf(want, sizeof want, "confirm_button=%s\n", standard[i]); settings_parse(want, &c); bad |= c.swapped; }
	settings_parse("sticks = On # x\n", &c); bad |= c.sticks != STICKS_ON;
	settings_parse("sticks=off\r\n", &c); bad |= c.sticks != STICKS_OFF;
	settings_parse("sticks=2\n", &c); bad |= c.sticks != STICKS_AUTO;
	if (bad) puts("FAILED: confirm_button or sticks");

	/* the sound buffer */
	static const struct { const char *file; int samples; } sound[] = { { "", 2048 }, { "audio_buffer=1024\n", 1024 }, { "audio_buffer=2048\n", 2048 },
		{ " audio_buffer = 4096 # mine\r\n", 4096 }, { "audio_buffer=512\n", 2048 }, { "audio_buffer=8192\n", 2048 }, { "audio_buffer=3000\n", 2048 }, { "audio_buffer=-1024\n", 2048 },
		{ "audio_buffer=1024x\n", 2048 }, { "audio_buffer=01024\n", 2048 }, { "audio_buffer=\n", 2048 }, { "audio_buffer=auto\n", 2048 }, { "#audio_buffer=1024\n", 2048 } };
	for (size_t i = 0; i < sizeof sound / sizeof *sound; i++) {
		settings_parse(sound[i].file, &c);
		int ok = c.audio_buffer == sound[i].samples;
		printf("%s: \"%.30s\": buffer %d\n", ok ? "ok" : "FAILED", sound[i].file, c.audio_buffer); bad |= !ok;
	}
	if (settings.audio_buffer != 2048) { puts("FAILED: the buffer without a settings file"); bad = 1; }
	/* a file as 1.2.93-3 writes it, and one with the player's changes */
	snprintf(want, sizeof want, "%s%s%s%s%s%s%s", known[0].line, known[1].line, known[2].line, known[3].line, known[4].line, known[5].line, known[6].line);
	for (int i = 0; i < 2; i++) {
		char file[4096], now[8192];
		snprintf(file, sizeof file, "%s%s", want, i ? "\r\n# my own note\r\n  fps = 30 # mine\r\nunknown=1\n\n" : "");
		snprintf(now, sizeof now, "%s# Sound buffer in samples: 1024, 2048 or 4096. Larger helps if the sound stutters, but sounds come a little later.\n"
		         "# Restart the game after a change.\naudio_buffer=2048\n", file);
		same(i ? "1.2.93-3, own lines: only audio_buffer is added" : "1.2.93-3: only audio_buffer is added", settings_complete(file), now);
		same("and stays then", settings_complete(now), now);
	}

	/* what is detected counts only for auto */
	static const struct { const char *found; int sticks; } detected[] = { { NULL, 1 }, { "", 1 }, { "0", 0 }, { "1", 1 }, { "2", 1 }, { "-1", 0 }, { "x", 1 } };
	for (int i = 0; i < 7; i++) {
		if (detected[i].found) setenv("ANALOG_STICKS", detected[i].found, 1); else unsetenv("ANALOG_STICKS");
		settings.sticks = STICKS_AUTO; int a = settings_has_sticks();
		settings.sticks = STICKS_ON; int y = settings_has_sticks();
		settings.sticks = STICKS_OFF; int n = settings_has_sticks();
		int ok = a == detected[i].sticks && y && !n;
		printf("%s: detected sticks: %s\n", ok ? "ok" : "FAILED", detected[i].found ? detected[i].found : "not known"); bad |= !ok;
	}

	/* files of 1.2.93 */
	static const char old_confirm[] =
		"# The button that confirms, by position: bottom, right, or auto (the system's layout).\n"
		"# The other one cancels, and X and Y are swapped to match. Restart the game after a change.\n"
		"# The game always shows Xbox button names: A is the button that confirms, whatever is printed on it.\n"
		"confirm_button=%s\n"
		"# Move the pointer on the maps with the D-pad: on, off, or auto (only on handhelds without sticks).\n"
		"# Use on if your handheld has no stick and the pointer does not move. Restart the game after a change.\n"
		"dpad_pointer=%s\n";
	static const char *const was[][3] = { { "auto", "auto", "auto" }, { "bottom", "on", "off" }, { "right", "off", "on" }, { "right", "maybe", "auto" } };
	for (int i = 0; i < 4; i++) {
		char file[4096], lines[2048];
		snprintf(lines, sizeof lines, old_confirm, was[i][0], was[i][1]);
		snprintf(file, sizeof file, "# mine\n%s%s%s%s%s%s", known[0].line, known[1].line, known[2].line, known[3].line, known[4].line, lines);
		snprintf(lines, sizeof lines, "%.*s%s\n", (int)(strlen(known[6].line) - 5), known[6].line, was[i][2]);
		snprintf(want, sizeof want, "# mine\n%s%s%s%s%s%s%s%s", known[0].line, known[1].line, known[2].line, known[3].line, known[4].line, known[5].line, lines, known[7].line);
		char *now = settings_complete(file);
		same("1.2.93: brought up to date", strdup(now), want);
		same("and stays then", settings_complete(now), now);
		free(now);
	}
	snprintf(want, sizeof want, "%s%s%s%s%s", known[0].line, known[1].line, known[2].line, known[3].line, known[4].line);
	char own_old[4096], own_new[4096];
	snprintf(own_old, sizeof own_old, "%s\t confirm_button = Right # x\r\n# y\r\n dpad_pointer = On # z\r\ndpad_pointer=off#", want);
	snprintf(own_new, sizeof own_new, "%s\t confirm_button = standard # x\r\n# y\r\n sticks = on # z\r\nsticks=on#\n%s", want, known[7].line);
	same("1.2.93: own comments, spaces and Windows line ends stay, the last line counts", settings_complete(own_old), own_new);
	snprintf(own_old, sizeof own_old, "%sconfirm_button=swapped\nsticks=on\ndpad_pointer=on\naudio_buffer=4096\n", want);
	same("sticks is there already: it counts", settings_complete(own_old), own_old);

	/* the game's settings.lua */
	static const struct { const char *what, *lua; int want, last; const char *result; int now; } tile[] = {
		{ "sticks, nothing written", "Settings = {\n[\"language\"] = 0, }", 0, -1, NULL, 0 },
		{ "no sticks, nothing written by anybody", "Settings = {\n[\"x\"] = 2, }", 1, -1, "Settings = {\n[\"dpad_select\"] = 1, \n[\"x\"] = 2, }", 1 },
		{ "from 1.2.93, turned off in the game: stays", "Settings = { [\"dpad_select\"] = 0, }", 1, -1, NULL, -1 },
		{ "then no sticks", "Settings = {\n[\"language\"] = 0, }", 1, 0, "Settings = {\n[\"dpad_select\"] = 1, \n[\"language\"] = 0, }", 1 },
		{ "then sticks again", "Settings = {\n[\"dpad_select\"] = 1, \n[\"x\"] = 2, }", 0, 1, "Settings = {\n[\"dpad_select\"] = 0, \n[\"x\"] = 2, }", 0 },
		{ "as it should be", "Settings = { [\"dpad_select\"] = 1, }", 1, 1, NULL, 1 },
		{ "turned off in the game: stays", "Settings = { [\"dpad_select\"] = 0, }", 1, 1, NULL, 1 },
		{ "turned on in the game: stays", "Settings = { [\"dpad_select\"] = 1, }", 0, 0, NULL, 0 },
		{ "from 1.2.93, as it should be", "Settings = { [\"dpad_select\"] = 1, }", 1, -1, NULL, 1 },
		{ "from 1.2.93, not known who wrote it: stays", "Settings = { [\"dpad_select\"] = 1, }", 0, -1, NULL, -1 },
		{ "another value: stays", "Settings = { [\"dpad_select\"] = 12, }", 0, 1, NULL, 1 },
		{ "no value: stays", "Settings = { [\"dpad_select\"]", 0, 1, NULL, 1 },
		{ "empty file: stays", "", 1, 0, NULL, 0 },
	};
	for (size_t i = 0; i < sizeof tile / sizeof *tile; i++) {
		int last = tile[i].last;
		char *r = settings_tile(tile[i].lua, tile[i].want, &last);
		int ok = last == tile[i].now && (r ? tile[i].result && !strcmp(r, tile[i].result) : !tile[i].result);
		printf("%s: one tile per press: %s\n", ok ? "ok" : "FAILED", tile[i].what); bad |= !ok; free(r);
	}
	free(all);
	if (bad) puts("FAILED");
	return bad;
}
