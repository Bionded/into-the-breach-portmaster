/* The player's settings, conf/port_settings.txt; see settings.c. */
#ifndef ITB_SETTINGS_H
#define ITB_SETTINGS_H
enum text_size { TEXT_AUTO, TEXT_LARGE, TEXT_NORMAL };
enum sticks { STICKS_AUTO, STICKS_ON, STICKS_OFF };
struct settings {
	int fps;       /* 60, 30, 0: no limit */
	double speed;  /* the pointer on the maps; 0: auto */
	enum text_size text;
	int show_fps;  /* 1: the frame rate is on the screen */
	int fps_position; /* its place, as on a number pad: 7 is the top left; never 5 */
	int swapped;   /* 1: A and B change places, X and Y too (input.c) */
	enum sticks sticks; /* has the handheld analog sticks? */
	int audio_buffer; /* samples: 1024, 2048 or 4096 */
};
extern struct settings settings;
/* Reads the file named by ITB_SETTINGS and adds the lines it lacks. */
void settings_load(void);
/* Has the handheld sticks? By the setting, or as PortMaster found (ANALOG_STICKS; not known: yes). */
int settings_has_sticks(void);
/* The game's own settings before it reads them: made at the first start with full screen and large font. Without sticks the
 * D-pad moves one tile per press, and that follows a change of "sticks" as long as the player has not changed it in the game. */
void settings_game(void);
/* Writes settings.fps; everything else in the file stays as it is. */
void settings_save_fps(void);
/* Writes one value; everything else in the file stays as it is. */
void settings_save(const char *name, const char *value);

/* The same on a file's content, for the test. The results are to be freed. */
void settings_parse(const char *file, struct settings *s);
char *settings_complete(const char *file);
/* The file with another value for name. Comments, spaces and all other lines stay; a missing line is added. */
char *settings_with(const char *file, const char *name, const char *value);
/* settings.lua with tile select on (1) or off (0), or NULL if it stays as it is. *last: what the port wrote last, -1: nothing. */
char *settings_tile(const char *lua, int want, int *last);
#endif
