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
	/* files from older packages, with fewer lines */
	snprintf(want, sizeof want, "%s%s%s", known[0].line, known[1].line, known[2].line);
	same("older file: show_fps=off and the place are added", settings_complete(want), all);
	snprintf(want, sizeof want, "%s%s%s%s", known[0].line, known[1].line, known[2].line, known[3].line);
	same("older file: the place is added", settings_complete(want), all);
	snprintf(want, sizeof want, "%s%s%s%s%s", known[0].line, known[1].line, known[2].line, known[3].line, known[4].line);
	same("older file: confirm_button is added", settings_complete(want), all);
	snprintf(want, sizeof want, "%s%s%s%s%s%s", known[0].line, known[1].line, known[2].line, known[3].line, known[4].line, known[5].line);
	same("older file: dpad_pointer is added", settings_complete(want), all);
	snprintf(want, sizeof want, "confirm_button=right\n%s%s%s%s%s%s", known[0].line, known[1].line, known[2].line, known[3].line, known[4].line, known[6].line);
	same("own confirm_button stays", settings_complete(want), want);
	same("older file: show_fps=on stays", settings_complete("fps=30\npointer_speed=2\ntext=large\nshow_fps=on\n"),
	     strcat(strcat(strcat(strcpy(want, "fps=30\npointer_speed=2\ntext=large\nshow_fps=on\n"), known[4].line), known[5].line), known[6].line));
	/* a file with only the first line */
	const char *old = "# Frames per second: 30 (saves battery), 60 or off. In the game: hold L1 and R1 and press Select.\nfps=30\n";
	snprintf(want, sizeof want, "%s%s%s%s%s%s%s", old, known[1].line, known[2].line, known[3].line, known[4].line, known[5].line, known[6].line);
	same("older file: new lines, own fps", settings_complete(old), want);
	is(want, 30, 0, TEXT_AUTO, 0);
	snprintf(want, sizeof want, "fps=off\n%s%s%s%s%s%s", known[1].line, known[2].line, known[3].line, known[4].line, known[5].line, known[6].line);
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
	settings_parse("confirm_button = Right # x\n", &c); bad |= c.confirm != CONFIRM_RIGHT;
	settings_parse("confirm_button=bottom\n", &c); bad |= c.confirm != CONFIRM_BOTTOM;
	settings_parse("confirm_button=left\n", &c); bad |= c.confirm != CONFIRM_AUTO;
	free(all);
	if (bad) puts("FAILED");
	return bad;
}
