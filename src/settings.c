/*
 * The player's settings: lines "name=value" in the file ITB_SETTINGS. The file is made here at the first start. Lines
 * missing from it are added, each with its comment; the player's own lines and comments always stay. A file of the release
 * 1.2.93 is brought up to date, see upgrade().
 */
#define _GNU_SOURCE
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "settings.h"

struct settings settings = { .fps = 60, .fps_position = 7, .audio_buffer = 2048 };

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
	{ "confirm_button",
	  "# Which button confirms: standard (the system's layout) or swapped (A and B change places, and so do X and Y).\n"
	  "# The game always shows Xbox button names: A is the button that confirms, whatever is printed on it.\n"
	  "# Restart the game after a change.\n"
	  "confirm_button=standard\n" },
	{ "sticks",
	  "# Does the handheld have analog sticks: on, off, or auto (what the system reports).\n"
	  "# Use off if the D-pad should move the pointer on the maps. Restart the game after a change.\n"
	  "sticks=auto\n" },
	{ "audio_buffer",
	  "# Sound buffer in samples: 1024, 2048 or 4096. Larger helps if the sound stutters, but sounds come a little later.\n"
	  "# Restart the game after a change.\n"
	  "audio_buffer=2048\n" },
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
	*s = (struct settings){ .fps = 60, .fps_position = 7, .audio_buffer = 2048 };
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
				s->swapped = !strcasecmp(w, "swapped");
				ok = s->swapped || !strcasecmp(w, "standard");
			} else if (i == 7) {
				ok = !strcmp(w, "1024") || !strcmp(w, "2048") || !strcmp(w, "4096");
				s->audio_buffer = ok ? atoi(w) : 2048;
			} else {
				s->sticks = !strcasecmp(w, "on") ? STICKS_ON : !strcasecmp(w, "off") ? STICKS_OFF : STICKS_AUTO;
				ok = s->sticks != STICKS_AUTO || !strcasecmp(w, "auto");
			}
			if (!ok) dprintf(2, "itb_settings: \"%s\" is not a valid value for %s, using the default\n", w, known[i].name);
		}
	}
}

static int sticks_found(void)
{
	const char *n = getenv("ANALOG_STICKS");
	char *end;
	if (!n || !*n) return 1;
	long found = strtol(n, &end, 10);
	return *end || found > 0;
}
int settings_has_sticks(void)
{
	return settings.sticks == STICKS_AUTO ? sticks_found() : settings.sticks == STICKS_ON;
}

static int value_is(const char *v, const char *word)
{
	size_t n = strlen(word);
	while (*v == ' ' || *v == '\t') v++;
	return !strncasecmp(v, word, n) && strchr(" \t\r\n#", v[n]); /* finds the end of the text too */
}
static const char *last_value(const char *file, const char *name)
{
	const char *last = NULL;
	for (const char *p = file, *v; *p; p = next_line(p)) if ((v = value_of(p, name))) last = v;
	return last;
}
/* s with its first "from" replaced; frees s */
static char *replaced(char *s, const char *from, const char *to)
{
	char *at = s ? strstr(s, from) : NULL, *out;
	if (!at || !(out = malloc(strlen(s) + strlen(to) + 1))) return s;
	sprintf(out, "%.*s%s%s", (int)(at - s), s, to, at + strlen(from));
	free(s);
	return out;
}
/* Settings of the release 1.2.93: dpad_pointer=on is sticks=off now and the other way round. confirm_button=bottom and right
 * depended on the system's layout and cannot be translated: they become standard. Its comments for the two are replaced. */
static char *upgrade(const char *file)
{
	static const char old_confirm[] =
		"# The button that confirms, by position: bottom, right, or auto (the system's layout).\n"
		"# The other one cancels, and X and Y are swapped to match. Restart the game after a change.\n"
		"# The game always shows Xbox button names: A is the button that confirms, whatever is printed on it.\n";
	static const char old_dpad[] =
		"# Move the pointer on the maps with the D-pad: on, off, or auto (only on handhelds without sticks).\n"
		"# Use on if your handheld has no stick and the pointer does not move. Restart the game after a change.\n";
	char *s = strdup(file), *t, comment[512];
	const char *v = s ? last_value(s, "confirm_button") : NULL;
	if (v && (value_is(v, "auto") || value_is(v, "bottom") || value_is(v, "right"))) {
		if (!(t = settings_with(s, "confirm_button", "standard"))) return s;
		free(s);
		snprintf(comment, sizeof comment, "%.*s", (int)(strstr(known[5].line, "\nconfirm_button=") + 1 - known[5].line), known[5].line);
		s = replaced(t, old_confirm, comment);
	}
	v = s ? last_value(s, "dpad_pointer") : NULL;
	if (v && !last_value(s, "sticks")) {
		if (!(t = settings_with(s, "dpad_pointer", value_is(v, "on") ? "off" : value_is(v, "off") ? "on" : "auto"))) return s;
		free(s);
		snprintf(comment, sizeof comment, "%.*s", (int)(strstr(known[6].line, "\nsticks=") + 1 - known[6].line), known[6].line);
		s = replaced(t, old_dpad, comment);
		for (const char *p = s; *p; p = next_line(p)) { /* the new name is shorter */
			char *at = (char *)p + strspn(p, " \t");
			if (value_of(p, "dpad_pointer")) { memcpy(at, "sticks", 6); memmove(at + 6, at + 12, strlen(at + 12) + 1); }
		}
	}
	return s;
}

char *settings_complete(const char *old)
{
	char *file = upgrade(old);
	if (!file) return NULL;
	size_t n = strlen(file), room = n + 2;
	for (int i = 0; i < KNOWN; i++) room += strlen(known[i].line);
	char *out = malloc(room);
	if (!out) { free(file); return NULL; }
	strcpy(out, file);
	for (int i = 0; i < KNOWN; i++) {
		int found = 0;
		for (const char *p = file; *p && !found; p = next_line(p)) found = value_of(p, known[i].name) != NULL;
		if (found) continue;
		if (*out && out[strlen(out) - 1] != '\n') strcat(out, "\n");
		strcat(out, known[i].line);
	}
	free(file);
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

/* ---- The game's own settings.lua ---- */

static const char TILE[] = "[\"dpad_select\"]";
char *settings_tile(const char *lua, int want, int *last)
{
	const char *at = strstr(lua, TILE), *brace = strchr(lua, '{');
	int now = 0;
	if (at) {
		at += strlen(TILE);
		at += strspn(at, " \t");
		if (*at++ != '=') return NULL;
		at += strspn(at, " \t");
		if ((*at != '0' && *at != '1') || isalnum((unsigned char)at[1]) || at[1] == '.') return NULL;
		now = *at - '0';
	}
	if (!at && *last < 0) *last = 0; /* nobody has written it yet */
	if (now == want) { *last = want; return NULL; }
	if (now != *last || !brace) return NULL; /* the player's own choice */
	char *out = malloc(strlen(lua) + 32);
	if (!out) return NULL;
	if (at) { strcpy(out, lua); out[at - lua] = (char)('0' + want); }
	else sprintf(out, "%.*s\n%s = %d, %s", (int)(brace + 1 - lua), lua, TILE, want, brace + 1);
	*last = want;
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
static int write_all(const char *path, const char *s)
{
	char tmp[4096];
	snprintf(tmp, sizeof tmp, "%s.new", path);
	FILE *f = fopen(tmp, "wb");
	int ok = f && fputs(s, f) >= 0;
	if (f && fclose(f)) ok = 0;
	if (ok && !rename(tmp, path)) return 1;
	dprintf(2, "itb_settings: %s was not saved: %m\n", path);
	return 0;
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
/* 1.2.93 kept no note of what it wrote. If the player says No, 0 is only the game's default. If they say Yes and none are
 * found, 1 is from the port. -1: not known, what is there counts as the player's choice. */
static int tile_without_note(enum sticks setting, int found)
{
	return setting == STICKS_OFF ? 0 : setting == STICKS_ON && !found ? 1 : -1;
}
void settings_game(void)
{
	const char *home = getenv("MACHISMO_HOME");
	char path[4096], mark[4096], s[128];
	int want = !settings_has_sticks();
	if (!home) return;
	snprintf(path, sizeof path, "%s/Library/Application Support/IntoTheBreach/settings.lua", home);
	snprintf(mark, sizeof mark, "%s/tile_select", home); /* what the port wrote last */
	if (access(path, F_OK)) {
		snprintf(s, sizeof s, "Settings = { [\"fullscreen\"] = 1, [\"large_font\"] = 1, %s = %d, }\n", TILE, want);
		if (write_all(path, s)) write_all(mark, want ? "1\n" : "0\n");
		return;
	}
	char *old = read_all(mark), *lua = read_all(path);
	int before = old && (*old == '0' || *old == '1') ? *old - '0' : -1, last = before;
	if (last < 0) last = tile_without_note(settings.sticks, sticks_found());
	char *new = lua ? settings_tile(lua, want, &last) : NULL;
	if ((!new || write_all(path, new)) && last != before) write_all(mark, last ? "1\n" : "0\n");
	free(old); free(lua); free(new);
}
void settings_save_fps(void)
{
	settings_save("fps", settings.fps == 30 ? "30" : settings.fps ? "60" : "off");
}
#endif
