/* The start of SDL, see init.c. */
#ifndef ITB_INIT_H
#define ITB_INIT_H
#include <stdint.h>
/* real: SDL's own SDL_Init, error: its SDL_GetError. Returns 0 or SDL's error code. */
int init_sdl(int (*real)(uint32_t), const char *(*error)(void), uint32_t flags);
#endif
