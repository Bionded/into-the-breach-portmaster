/* The debug log: what the game asks for, sound, C++ exceptions and Lua errors. It goes to the game's error.txt. */
#ifndef ITB_LOG_H
#define ITB_LOG_H
#include <stdio.h>
#include <stdlib.h>
/* The one switch: 1 writes it without ITB_SHIM_LOG, 0 only with ITB_SHIM_LOG=1. ITB_SHIM_LOG=0 always turns it off. */
enum { LOG_BY_DEFAULT = 1 };
/* No more lines than this from one place in the code, should the game ask the same again and again. */
enum { LOG_LINES = 300 };
static inline int log_on(void)
{
	const char *s = getenv("ITB_SHIM_LOG");
	return s && *s ? *s != '0' || s[1] : LOG_BY_DEFAULT;
}
#define LOG(...) do { \
	static int lines; \
	if (lines < LOG_LINES && log_on()) { lines++; dprintf(2, "itb_shim: " __VA_ARGS__); } \
} while (0)
#endif
