#include "gfx.h"
#include "font.h"
#include "looks.h"
#include <string.h>

void gfx_init(void) { font_init(); looks_init(); }

uint16_t blend(uint16_t d, uint16_t s, int a)
{
    if (a <= 0) return d;
    if (a >= 32) return s;
    int dr = d & 31, dg = (d >> 5) & 31, db = (d >> 10) & 31;
    int sr = s & 31, sg = (s >> 5) & 31, sb = (s >> 10) & 31;
    dr += ((sr - dr) * a) >> 5;
    dg += ((sg - dg) * a) >> 5;
    db += ((sb - db) * a) >> 5;
    return (uint16_t)(dr | (dg << 5) | (db << 10) | 0x8000);
}

int g_x0 = 0, g_x1 = SCR_W, g_y0 = 0, g_y1 = SCR_H;
void g_clip(int x0, int x1, int y0, int y1) { g_x0 = x0; g_x1 = x1; g_y0 = y0; g_y1 = y1; }
HOT static int clip(int *x, int *y, int *w, int *h)
{
    if (*x < g_x0) { *w += *x - g_x0; *x = g_x0; }
    if (*y < g_y0) { *h += *y - g_y0; *y = g_y0; }
    if (*x + *w > g_x1) *w = g_x1 - *x;
    if (*y + *h > g_y1) *h = g_y1 - *y;
    return *w > 0 && *h > 0;
}

void g_pixel(FB fb, int x, int y, uint16_t c)
{
    if (x >= g_x0 && x < g_x1 && y >= g_y0 && y < g_y1) fb[y * SCR_W + x] = c;
}

HOT void g_fill(FB fb, int x, int y, int w, int h, uint16_t c)
{
    if (!clip(&x, &y, &w, &h)) return;
    uint32_t cc = c | (uint32_t)c << 16;
    for (uint16_t *row = fb + y * SCR_W + x; h > 0; h--, row += SCR_W) {
        uint16_t *p = row; int n = w;
        if ((uintptr_t)p & 2) { *p++ = c; n--; }
        uint32_t *q = (uint32_t *)p;
        for (; n >= 8; n -= 8, q += 4) { q[0] = cc; q[1] = cc; q[2] = cc; q[3] = cc; }
        for (; n >= 2; n -= 2) *q++ = cc;
        if (n) *(uint16_t *)q = c;
    }
}

void g_blend_rect(FB fb, int x, int y, int w, int h, uint16_t c, int a)
{
    if (!clip(&x, &y, &w, &h)) return;
    for (int j = 0; j < h; j++) {
        uint16_t *p = fb + (y + j) * SCR_W + x;
        for (int i = 0; i < w; i++) p[i] = blend(p[i], c, a);
    }
}

void g_vgrad(FB fb, int x, int y, int w, int h, uint16_t c1, uint16_t c2)
{
    if (h <= 0) return;
    for (int j = 0; j < h; j++) {
        int a = (h > 1) ? (j * 32) / (h - 1) : 0;
        g_fill(fb, x, y + j, w, 1, blend(c1, c2, a));
    }
}

void g_stipple(FB fb, int x, int y, int w, int h, uint16_t c)
{
    if (!clip(&x, &y, &w, &h)) return;
    for (int j = 0; j < h; j++) {
        uint16_t *p = fb + (y + j) * SCR_W + x;
        for (int i = (x + y + j) & 1; i < w; i += 2) p[i] = c;
    }
}

void g_rect(FB fb, int x, int y, int w, int h, uint16_t c)
{
    g_fill(fb, x, y, w, 1, c);
    g_fill(fb, x, y + h - 1, w, 1, c);
    g_fill(fb, x, y, 1, h, c);
    g_fill(fb, x + w - 1, y, 1, h, c);
}

// Horizontal inset of row j in a rounded rect of height h and corner radius r.
static int corner_inset(int j, int h, int r)
{
    int d = -1;
    if (j < r) d = r - 1 - j;
    else if (j >= h - r) d = j - (h - r);
    if (d < 0) return 0;
    // circle of radius r centred at (r-0.5): inset = r - sqrt(r^2 - (d+0.5)^2)
    int rr = r * r * 4, dy = 2 * d + 1;
    int inset = r;
    for (int k = 0; k <= r; k++) {
        int dx = 2 * (r - k) - 1; // distance from centre to pixel k's centre, doubled
        if (dx * dx + dy * dy <= rr) { inset = k; break; }
    }
    return inset;
}

void g_rrect(FB fb, int x, int y, int w, int h, int r, uint16_t c)
{
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    for (int j = 0; j < r; j++) { // corners are symmetric, the middle is one block
        int in = corner_inset(j, h, r);
        g_fill(fb, x + in, y + j, w - 2 * in, 1, c); g_fill(fb, x + in, y + h - 1 - j, w - 2 * in, 1, c);
    }
    g_fill(fb, x, y + r, w, h - 2 * r, c);
}

void g_rrect_blend(FB fb, int x, int y, int w, int h, int r, uint16_t c, int a)
{
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    for (int j = 0; j < h; j++) {
        int in = corner_inset(j, h, r);
        g_blend_rect(fb, x + in, y + j, w - 2 * in, 1, c, a);
    }
}

void g_rrect_outline(FB fb, int x, int y, int w, int h, int r, uint16_t c)
{
    if (r * 2 > h) r = h / 2;
    if (r * 2 > w) r = w / 2;
    int prev = corner_inset(0, h, r);
    g_fill(fb, x + prev, y, w - 2 * prev, 1, c);
    g_fill(fb, x + prev, y + h - 1, w - 2 * prev, 1, c);
    int e = r + 1; if (h > 2 * e) { g_fill(fb, x, y + e, 1, h - 2 * e, c); g_fill(fb, x + w - 1, y + e, 1, h - 2 * e, c); }
    for (int j = 1; j < h - 1; j++) {
        if (j == e && h > 2 * e) j = h - e;
        if (j >= h - 1) break;
        int in = corner_inset(j, h, r);
        int nb = corner_inset(j < h / 2 ? j - 1 : j + 1, h, r);
        int len = nb - in; // pixels needed to connect to neighbour row
        if (len < 1) len = 1;
        g_fill(fb, x + in, y + j, len, 1, c);
        g_fill(fb, x + w - in - len, y + j, len, 1, c);
    }
}

void g_circle(FB fb, int cx, int cy, int r, uint16_t c)
{
    for (int dy = -r; dy <= r; dy++) {
        int dx = 0;
        while ((dx + 1) * (dx + 1) + dy * dy <= r * r + r) dx++;
        g_fill(fb, cx - dx, cy + dy, 2 * dx + 1, 1, c);
    }
}

void g_ellipse_blend(FB fb, int cx, int cy, int rx, int ry, uint16_t c, int a)
{
    if (rx <= 0 || ry <= 0) return;
    for (int dy = -ry; dy <= ry; dy++) {
        // dx = rx * sqrt(1 - (dy/ry)^2), integer search
        int dx = 0;
        while ((long)(dx + 1) * (dx + 1) * ry * ry + (long)dy * dy * rx * rx <= (long)rx * rx * ry * ry) dx++;
        g_blend_rect(fb, cx - dx, cy + dy, 2 * dx + 1, 1, c, a);
    }
}

// ---------------------------------------------------------------- text

int g_textw(const char *s, int scale)
{
    if (scale > 1) return t_width(scale > 2 ? F34 : F20, s);
    int w = 0;
    for (; *s; s++) w += (font_get(*s)->w + 1) * scale;
    return w > 0 ? w - scale : 0;
}

// Draws rows of bits (bit n = column n); each set bit is a scale x scale block.
HOT static void bits(FB fb, int x, int y, const uint16_t *rows, int nr, uint16_t c, int k)
{
    int inside = x >= g_x0 && x + 12 * k <= g_x1 && y >= g_y0 && y + nr * k <= g_y1; if (y >= g_y1 || y + nr * k <= g_y0) return;
    for (int r = 0; r < nr; r++) {
        uint32_t b = rows[r];
        if (k == 1 && inside) { uint16_t *p = fb + (y + r) * SCR_W + x; for (; b; b >>= 1, p++) if (b & 1) *p = c; }
        else for (int i = 0; b; ) { // merge runs
            if (!(b & 1)) { b >>= 1; i++; continue; }
            int n = 0; while (b & 1) { b >>= 1; n++; }
            g_fill(fb, x + i * k, y + r * k, n * k, k, c); i += n;
        }
    }
}

void g_text(FB fb, int x, int y, const char *s, uint16_t c, int scale) // 1: small pixel letters, 2 and more: the big ones
{
    if (scale > 1) { t_draw(fb, scale > 2 ? F34 : F20, x, y, s, c); return; }
    if (y >= g_y1 || y + FONT_ROWS <= g_y0) return;
    for (; *s; s++) {
        const Glyph *g = font_get(*s); uint16_t rows[FONT_ROWS];
        for (int r = 0; r < FONT_ROWS; r++) rows[r] = g->rows[r];
        bits(fb, x, y, rows, FONT_ROWS, c, scale);
        x += (g->w + 1) * scale;
    }
}

void g_text_shadow(FB fb, int x, int y, const char *s, uint16_t c, uint16_t sh, int scale)
{
    if (scale == 1) g_text(fb, x + 1, y + 1, s, sh, 1);
    g_text(fb, x, y, s, c, scale);
}

void g_text_outline(FB fb, int x, int y, const char *s, uint16_t c, uint16_t ol, int scale)
{
    if (scale == 1) { // fatten each glyph by one pixel once instead of drawing it 8 times
        int gx = x;
        for (const char *q = s; *q; q++) {
            const Glyph *g = font_get(*q); uint16_t rows[FONT_ROWS + 2] = {0};
            for (int r = 0; r < FONT_ROWS; r++) { uint16_t b = g->rows[r]; b |= b << 1 | b << 2; rows[r] |= b; rows[r + 1] |= b; rows[r + 2] |= b; }
            bits(fb, gx - 1, y - 1, rows, FONT_ROWS + 2, ol, 1); gx += g->w + 1;
        }
    }
    g_text(fb, x, y, s, c, scale);
}

void g_text_center(FB fb, int cx, int y, const char *s, uint16_t c, uint16_t sh, int scale)
{
    int x = cx - g_textw(s, scale) / 2;
    if (sh) g_text_shadow(fb, x, y, s, c, sh, scale);
    else g_text(fb, x, y, s, c, scale);
}

// Copies the next word-wrapped line of s (max width w) into buf; returns
// pointer to the start of the following line, or NULL at the end.
static const char *next_line(const char *s, int w, char *buf, int bufsz)
{
    while (*s == ' ') s++;
    if (!*s) return NULL;
    int n = 0, last_space = -1;
    const char *p = s;
    while (*p && *p != '\n') {
        if (n >= bufsz - 1) break;
        buf[n] = *p;
        buf[n + 1] = 0;
        if (g_textw(buf, 1) > w) {
            if (last_space > 0) { n = last_space; p = s + last_space; }
            break;
        }
        if (*p == ' ') last_space = n;
        n++;
        p++;
    }
    if (n == 0 && *p && *p != '\n') { buf[0] = *p; n = 1; p++; } // one huge char
    buf[n] = 0;
    if (*p == '\n') p++;
    return p;
}

int g_text_wrap(FB fb, int x, int y, int w, const char *s, uint16_t c, uint16_t sh, int lineh)
{
    char buf[128];
    int lines = 0;
    while (s && *s) {
        s = next_line(s, w, buf, sizeof buf);
        if (!s) break;
        if (fb) {
            if (sh) g_text_shadow(fb, x, y + lines * lineh, buf, c, sh, 1);
            else g_text(fb, x, y + lines * lineh, buf, c, 1);
        }
        lines++;
    }
    return lines;
}

int g_text_wrap_lines(int w, const char *s) { return g_text_wrap(0, 0, 0, w, s, 0, 0, 0); }

// ---------------------------------------------------------------- images

HOT void g_img(FB fb, const uint16_t *p, int w, int h, int x, int y)
{
    int x0 = x < g_x0 ? g_x0 - x : 0, x1 = x + w > g_x1 ? g_x1 - x : w, j0 = y < g_y0 ? g_y0 - y : 0, j1 = y + h > g_y1 ? g_y1 - y : h;
    for (int j = j0; j < j1; j++) {
        const uint16_t *s = p + j * w; uint16_t *d = fb + (y + j) * SCR_W + x;
        for (int i = x0; i < x1; i++) if (s[i]) d[i] = s[i];
    }
}

void g_img_scale(FB fb, const uint16_t *p, int w, int h, int x, int y, int k)
{
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++)
        if (p[j * w + i]) g_fill(fb, x + i * k, y + j * k, k, k, p[j * w + i]);
}

void g_img_tint(FB fb, const uint16_t *p, int w, int h, int x, int y, uint16_t c, int a)
{
    if (y >= g_y1 || y + h <= g_y0 || x >= g_x1 || x + w <= g_x0) return;
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++)
        if (p[j * w + i]) g_pixel(fb, x + i, y + j, blend(p[j * w + i], c, a));
}
