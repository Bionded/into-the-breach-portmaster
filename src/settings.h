/* The player's settings, conf/port_settings.txt; see settings.c. */
#ifndef ITB_SETTINGS_H
#define ITB_SETTINGS_H
enum text_size { TEXT_AUTO, TEXT_LARGE, TEXT_NORMAL };
enum confirm { CONFIRM_AUTO, CONFIRM_BOTTOM, CONFIRM_RIGHT };
struct settings {
	int fps;       /* 60, 30, 0: no limit */
	double speed;  /* the pointer on the maps; 0: auto */
	enum text_size text;
	int show_fps;  /* 1: the frame rate is on the screen */
	int fps_position; /* its place, as on a number pad: 7 is the top left; never 5 */
	enum confirm confirm; /* the button that confirms; the launcher does the work */
};
extern struct settings settings;
/* Reads the file named by ITB_SETTINGS and adds the lines it lacks. */
void settings_load(void);
/* Writes settings.fps; everything else in the file stays as it is. */
void settings_save_fps(void);
/* Writes one value; everything else in the file stays as it is. */
void settings_save(const char *name, const char *value);

/* The same on a file's content, for the test. The results are to be freed. */
void settings_parse(const char *file, struct settings *s);
char *settings_complete(const char *file);
/* The file with another value for name. Comments, spaces and all other lines stay; a missing line is added. */
char *settings_with(const char *file, const char *name, const char *value);
#endif
