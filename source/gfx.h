// Software renderer for 256x192 16-bit (ABGR1555) framebuffers.
#ifndef GFX_H
#define GFX_H

#include <stdint.h>

#ifdef ARM9
#include <nds.h>
#undef RGB8
#define HOT ITCM_CODE   // runs from the fast on-chip memory
#else
#define HOT
#endif

#define SCR_W 256
#define SCR_H 192

// DS bitmap backgrounds need bit 15 set for a pixel to be visible.
#define RGB(r, g, b) ((uint16_t)(((r) & 31) | (((g) & 31) << 5) | (((b) & 31) << 10) | 0x8000))
// Same, from 8-bit-per-channel values.
#define RGB8(r, g, b) RGB((r) >> 3, (g) >> 3, (b) >> 3)

typedef uint16_t *FB;
extern int g_x0, g_x1, g_y0, g_y1; // nothing is drawn outside x0 <= x < x1, y0 <= y < y1
void g_clip(int x0, int x1, int y0, int y1);

void gfx_init(void);

uint16_t blend(uint16_t d, uint16_t s, int a); // a: 0..32

void g_fill(FB fb, int x, int y, int w, int h, uint16_t c);
void g_blend_rect(FB fb, int x, int y, int w, int h, uint16_t c, int a);
void g_vgrad(FB fb, int x, int y, int w, int h, uint16_t c1, uint16_t c2);
void g_stipple(FB fb, int x, int y, int w, int h, uint16_t c); // checkerboard
void g_rect(FB fb, int x, int y, int w, int h, uint16_t c);
void g_rrect(FB fb, int x, int y, int w, int h, int r, uint16_t c);
void g_rrect_blend(FB fb, int x, int y, int w, int h, int r, uint16_t c, int a);
void g_rrect_outline(FB fb, int x, int y, int w, int h, int r, uint16_t c);
void g_circle(FB fb, int cx, int cy, int r, uint16_t c);
void g_ellipse_blend(FB fb, int cx, int cy, int rx, int ry, uint16_t c, int a);
void g_pixel(FB fb, int x, int y, uint16_t c);

int g_textw(const char *s, int scale);
void g_text(FB fb, int x, int y, const char *s, uint16_t c, int scale);
void g_text_shadow(FB fb, int x, int y, const char *s, uint16_t c, uint16_t sh, int scale);
void g_text_outline(FB fb, int x, int y, const char *s, uint16_t c, uint16_t ol, int scale);
void g_text_center(FB fb, int cx, int y, const char *s, uint16_t c, uint16_t sh, int scale);
// Word-wrapped text; returns the number of lines drawn.
int g_text_wrap(FB fb, int x, int y, int w, const char *s, uint16_t c, uint16_t sh, int lineh);
// Number of lines g_text_wrap would use.
int g_text_wrap_lines(int w, const char *s);

// 16-bit images, 0 = transparent.
void g_img(FB fb, const uint16_t *p, int w, int h, int x, int y);
void g_img_scale(FB fb, const uint16_t *p, int w, int h, int x, int y, int scale);
void g_img_tint(FB fb, const uint16_t *p, int w, int h, int x, int y, uint16_t c, int a);

#endif
