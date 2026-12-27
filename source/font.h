#ifndef FONT_H_INCLUDED
#define FONT_H_INCLUDED

#include <stdint.h>

#define FONT_ROWS 9
#define FONT_H 7     // cap height
#define FONT_LINE 10 // recommended line height

typedef struct {
    uint8_t w;
    uint8_t rows[FONT_ROWS]; // bit n = column n
} Glyph;

void font_init(void);
const Glyph *font_get(char c);

#endif
