/* Bitmap fonts are read when they are used, and their pages when they are drawn; see fonts.c. */
#ifndef ITB_FONTS_H
#define ITB_FONTS_H
/* After the game is loaded. */
void fonts_init(void);
/* After each swap: gives up pages that were not drawn for long. */
void fonts_frame(void);
#endif
