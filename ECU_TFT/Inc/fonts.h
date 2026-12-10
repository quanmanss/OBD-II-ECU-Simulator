
#ifndef FONTS_H
#define FONTS_H

#include <stdint.h>

/* Font dimensions */
#define FONT_WIDTH       5
#define FONT_HEIGHT      7
#define FONT_SPACING     1

/* ASCII character range */
#define FONT_FIRST_CHAR  32
#define FONT_LAST_CHAR   126
#define FONT_CHAR_COUNT  95

/* Bitmap font table */
extern const uint8_t Font5x7[FONT_CHAR_COUNT][FONT_WIDTH];

/* Get character bitmap */
const uint8_t *FONT_GetChar(char character);

#endif /* FONTS_H */
