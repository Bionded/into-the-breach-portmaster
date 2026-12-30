/* The game's buttons, see input.c. */
#ifndef ITB_INPUT_H
#define ITB_INPUT_H
/* Changes the button of an SDL_Event before the game sees it. */
void input_event(void *event);
#endif
