/*
 * The player's settings: lines "name=value" in the file ITB_SETTINGS. The file is made here at the first start. One from an older package
 * gets the lines it lacks, each with its comment; the player's own lines and comments always stay.
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "settings.h"

struct settings settings = { 60, 0, TEXT_AUTO, 0, 7, CONFIRM_AUTO };

static const struct { const char *name, *line; } known[] = {
	{ "fps",
	  "# Frame limit in frames per second: 30 (saves battery), 60 or off. To change it in the game, hold L1 and R1 and press Select.\n"
	  "fps=60\n" },
	{ "pointer_speed",
	  "# Pointer speed on the maps: auto, or a number from 0.5 to 3. 1 is the game's own speed.\n"
	  "# auto is 1.25 on large screens where the image is enlarged, and 1 on all others. Restart the game after a change.\n"
	  "pointer_speed=auto\n" },
	{ "text",
	  "# Size of text and panels: auto, large, or normal (the game's own size). Restart the game after a change.\n"
	  "# Small screens, such as 640x480, cannot show larger text.\n"
	  "text=auto\n" },
	{ "show_fps",
	  "# Show the frames per second on the screen: on or off. Restart the game after a change.\n"
	  "show_fps=off\n" },
	{ "fps_position",
	  "# Where that number appears, laid out like a number pad. In the corners it can cover the game's buttons or text.\n"
	  "#   7 8 9    top left,    top,    top right\n"
	  "#   4   6    left,                right\n"
	  "#   1 2 3    bottom left, bottom, bottom right\n"
	  "fps_position=7\n" },
	{ "confirm_button", /* the launcher reads it too, and does the work */
	  "# The button that confirms, by position: bottom, right, or auto (the system's layout).\n"
	  "# The other one cancels, and X and Y are swapped to match. Restart the game after a change.\n"
	  "# The game always shows Xbox button names: A is the button that confirms, whatever is printed on it.\n"
	  "confirm_button=auto\n" },
	{ "dpad_pointer", /* only the launcher reads it */
	  "# Move the pointer on the maps with the D-pad: on, off, or auto (only on handhelds without sticks).\n"
	  "# Use on if your handheld has no stick and the pointer does not move. Restart the game after a change.\n"
	  "dpad_pointer=auto\n" },
};
enum { KNOWN = sizeof known / sizeof *known };

/* The value of a line "name = value", or NULL if the line is not one of name. */
static const char *value_of(const char *line, const char *name)
{
	size_t n = strlen(name);
	while (*line == ' ' || *line == '\t') line++;
	if (strncmp(line, name, n)) return NULL;
	for (line += n; *line == ' ' || *line == '\t'; line++) { }
	return *line == '=' ? line + 1 : NULL;
}
static const char *next_line(const char *p)
{
	const char *e = strchr(p, '\n');
	return e ? e + 1 : p + strlen(p);
}
/* Without strtod: its decimal point depends on the locale. Returns 0 if this is not a number from 0.5 to 3. */
static double number(const char *s)
{
	double v = 0, unit = 1;
	int digits = 0;
	for (; isdigit((unsigned char)*s) && digits < 9; s++, digits++) v = v * 10 + (*s - '0');
	if (*s == '.' || *s == ',')
		for (s++; isdigit((unsigned char)*s) && digits < 9; s++, digits++) v += (*s - '0') * (unit /= 10);
	return digits && !*s && v >= 0.5 && v <= 3 ? v : 0;
}

void settings_parse(const char *file, struct settings *s)
{
	*s = (struct settings){ 60, 0, TEXT_AUTO, 0, 7, CONFIRM_AUTO };
	for (const char *p = file; *p; p = next_line(p)) {
		for (int i = 0; i < KNOWN; i++) {
			const char *v = value_of(p, known[i].name);
			char w[32];
			size_t n = 0;
			int ok = 1;
			if (!v) continue;
			while (*v == ' ' || *v == '\t') v++;
			while (n < sizeof w - 1 && v[n] && !strchr(" \t\r\n#", v[n])) { w[n] = v[n]; n++; }
			w[n] = 0;
			if (i == 0) {
				s->fps = !strcmp(w, "30") ? 30 : !strcasecmp(w, "off") || !strcmp(w, "0") ? 0 : 60;
				ok = s->fps != 60 || !strcmp(w, "60");
			} else if (i == 1) {
				s->speed = number(w);
				ok = s->speed != 0 || !strcasecmp(w, "auto");
			} else if (i == 2) {
				s->text = !strcasecmp(w, "large") ? TEXT_LARGE : !strcasecmp(w, "normal") ? TEXT_NORMAL : TEXT_AUTO;
				ok = s->text != TEXT_AUTO || !strcasecmp(w, "auto");
			} else if (i == 3) {
				s->show_fps = !strcasecmp(w, "on") || !strcmp(w, "1");
				ok = s->show_fps || !strcasecmp(w, "off") || !strcmp(w, "0");
			} else if (i == 4) {
				ok = w[0] >= '1' && w[0] <= '9' && w[0] != '5' && !w[1];
				s->fps_position = ok ? w[0] - '0' : 7;
			} else if (i == 5) {
				s->confirm = !strcasecmp(w, "bottom") ? CONFIRM_BOTTOM : !strcasecmp(w, "right") ? CONFIRM_RIGHT : CONFIRM_AUTO;
				ok = s->confirm != CONFIRM_AUTO || !strcasecmp(w, "auto");
			} else {
				ok = !strcasecmp(w, "on") || !strcasecmp(w, "off") || !strcasecmp(w, "auto");
			}
			if (!ok) dprintf(2, "itb_settings: \"%s\" is not a valid value for %s, using the default\n", w, known[i].name);
		}
	}
}

char *settings_complete(const char *file)
{
	size_t n = strlen(file), room = n + 2;
	for (int i = 0; i < KNOWN; i++) room += strlen(known[i].line);
	char *out = malloc(room);
	if (!out) return NULL;
	strcpy(out, file);
	for (int i = 0; i < KNOWN; i++) {
		int found = 0;
		for (const char *p = file; *p && !found; p = next_line(p)) found = value_of(p, known[i].name) != NULL;
		if (found) continue;
		if (*out && out[strlen(out) - 1] != '\n') strcat(out, "\n");
		strcat(out, known[i].line);
	}
	return out;
}

char *settings_with(const char *file, const char *name, const char *value)
{
	size_t room = strlen(file) + strlen(name) + strlen(value) + 4;
	for (const char *p = file; *p; p = next_line(p)) if (value_of(p, name)) room += strlen(value);
	char *out = malloc(room), *o = out;
	int found = 0;
	if (!out) return NULL;
	for (const char *p = file, *end; *p; p = end) {
		const char *v = value_of(p, name);
		end = next_line(p);
		if (v) { /* only the value changes. In all lines of that name: the last one counts */
			while (*v == ' ' || *v == '\t') v++;
			memcpy(o, p, (size_t)(v - p)); o += v - p;
			o += sprintf(o, "%s", value);
			p = v + strcspn(v, " \t\r\n#");
			found = 1;
		}
		memcpy(o, p, (size_t)(end - p));
		o += end - p;
	}
	if (!found) o += sprintf(o, "%s%s=%s\n", o > out && o[-1] != '\n' ? "\n" : "", name, value);
	*o = 0;
	return out;
}

#ifndef SETTINGS_TEST
static char *read_all(const char *path)
{
	FILE *f = fopen(path, "rb");
	char *s = calloc(1, 65536);
	if (f && s && fread(s, 1, 65535, f) == 65535) { free(s); s = NULL; } /* not a settings file: leave it alone */
	if (f) fclose(f);
	return s;
}
/* A new file takes the place of the old one, so that an empty battery cannot leave half of it. */
static void write_all(const char *path, const char *s)
{
	char tmp[4096];
	snprintf(tmp, sizeof tmp, "%s.new", path);
	FILE *f = fopen(tmp, "wb");
	int ok = f && fputs(s, f) >= 0;
	if (f && fclose(f)) ok = 0;
	if (!ok || rename(tmp, path)) dprintf(2, "itb_settings: %s was not saved: %m\n", path);
}

void settings_load(void)
{
	const char *path = getenv("ITB_SETTINGS");
	char *old = path ? read_all(path) : NULL, *all = old ? settings_complete(old) : NULL;
	if (all) {
		settings_parse(all, &settings);
		if (strcmp(all, old)) write_all(path, all);
	}
	free(old); free(all);
}
void settings_save(const char *name, const char *value)
{
	const char *path = getenv("ITB_SETTINGS");
	char *old = path ? read_all(path) : NULL, *all = old ? settings_with(old, name, value) : NULL;
	if (all && strcmp(all, old)) write_all(path, all);
	free(old); free(all);
}
void settings_save_fps(void)
{
	settings_save("fps", settings.fps == 30 ? "30" : settings.fps ? "60" : "off");
}
#endif
