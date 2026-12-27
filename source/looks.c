#include "looks.h"
#include "assets.h"
#include <math.h>
#include <string.h>

static int unlz(const uint8_t *s, uint8_t *d)
{
    int n = s[0] | s[1] << 8 | s[2] << 16 | s[3] << 24; uint8_t *o = d, *e = d + n; s += 4;
    for (;;) {
        int t = *s++, l = t >> 4, m = (t & 15) + 4; if (l == 15) { int x; do { x = *s++; l += x; } while (x == 255); }
        memcpy(o, s, l); o += l; s += l; if (o >= e) return n;
        const uint8_t *q = o - (s[0] | s[1] << 8); s += 2; if (m == 19) { int x; do { x = *s++; m += x; } while (x == 255); }
        while (m--) *o++ = *q++;
    }
}
#define ART(X) X(cards) X(backs) X(frames) X(f12) X(f20) X(f34) X(sprites)
#define X(n) static uint8_t ram_##n[z_##n##_full + 8] __attribute__((aligned(32)));
ART(X)
#undef X
#define A(n) (const uint16_t *)ram_##n
const uint8_t *art_sprites = ram_sprites, *art_card_px = ram_cards + 128;
const uint16_t *art_cards = A(cards), *art_backs = A(backs), *art_frames = A(frames);
static int16_t SINE[257];
static void light_init(void);
void looks_init(void)
{
    light_init();
    for (int i = 0; i < 257; i++) SINE[i] = lrintf(sinf(i * 6.2831853f / 1024) * 256);
#define X(n) unlz(z_##n, ram_##n);
    ART(X)
#undef X
}
int isin(int a) { a &= 1023; return a < 256 ? SINE[a] : a < 512 ? SINE[512 - a] : a < 768 ? -SINE[a - 512] : -SINE[1024 - a]; }
int ease(int t, int n) { if (t >= n) return 0; if (t < 0) t = 0; int k = 256 - t * 256 / n; return k * k / 256 * k / 256; }
int spring(int t, int n) { if (t >= n) return 256; if (t <= 0) return 0; int k = 256 - t * 256 / n; k = k * k / 256; return 256 - k * icos(t * 700 / n) / 256; }

// ---------------------------------------------------------------- what is behind
static uint8_t scene_ram[BG_HEAD + 1536 + 768 * 32 + 16] __attribute__((aligned(32))), scene_pal[2][2304]; static int scene_is = -1, pal_is[2] = {-1, -1};
const uint8_t *look_scene(int scr, int bg)
{
    static const uint8_t *const Z[] = {BG_LIST}; if (scene_is != bg) { unlz(Z[bg], scene_ram); scene_is = bg; } if (pal_is[scr] != bg) { memcpy(scene_pal[scr], scene_ram + 4, 2304); pal_is[scr] = bg; } return scene_ram;
}
// Light to colour. A byte v stands for the light (v / 255)^2 * 2.5; the sum goes through the same curve as curve() in tools/looks.py. Two tables: a fine one for the dark
static uint8_t lut_lo[1024], lut_hi[2048];
static void light_init(void)
{
    for (int i = 0; i < 1024 + 2048; i++) { float x = (i < 1024 ? i * 8 + 4 : (i - 1024) * 128 + 64) * 2.5f / 65025, y = powf(x * (1 + x / 7) / (1 + x), 1 / 2.2f); y = (y - .035f) * 1.06f * 32; int v = y < 0 ? 0 : y > 31 ? 31 : (int)y; if (i < 1024) lut_lo[i] = v; else lut_hi[i - 1024] = v; }
}
HOT static void relight(const uint8_t *p, int groups, int n, const Light *li, uint16_t *out)
{
    out[0] = 0x8000; p += groups * 3; const uint8_t *lo = lut_lo, *hi = lut_hi;
    for (int i = 1; i < n; i++) {
        int r = 0, g = 0, b = 0; for (int k = 0; k < groups; k++, p += 3) { const int16_t *q = li->g[k]; r += p[0] * p[0] * q[0]; g += p[1] * p[1] * q[1]; b += p[2] * p[2] * q[2]; }
        r >>= 8; g >>= 8; b >>= 8; int m = (r + g + b) * 43 >> 10; r += r >> 3; g += g >> 3; b += b >> 3; r -= m; g -= m; b -= m; // a little more colourful
#define LUT(x) (x < 0 ? 0 : x < 8192 ? lo[x >> 3] : x < 262144 ? hi[x >> 7] : 31)
        out[i] = LUT(r) | LUT(g) << 5 | LUT(b) << 10 | 0x8000;
    }
}
void look_light(int scr, int bg, uint16_t *pal, const Light *li) { if (pal_is[scr] != bg) look_scene(scr, bg); relight(scene_pal[scr], 3, 240, li, pal); pal[0] = 0x8000; }

// ---------------------------------------------------------------- the opponents
typedef struct { uint32_t off; uint8_t x, y, w, h; } FoePart;
uint16_t foe_px[FOE_W * FOE_H] __attribute__((aligned(32))); static int foe_is = -1, slot_is[4] = {-1, -1, -1, -1};
static uint8_t foe_pal[256 * 12] __attribute__((aligned(4))), slot_body[FOE_BODY_MAX + 8], slot_head[2][FOE_HEAD_MAX + 8], slot_arms[FOE_ARMS_MAX + 8];
static const uint8_t *foe_part(int part, int keep) // unpacked; keep: the head that must stay
{
    static const uint8_t *const Z[] = {FOE_LIST}; const uint8_t *z = Z[foe_is]; const FoePart *t = (const FoePart *)z; int s = part == 0 ? 0 : part > 7 ? 3 : slot_is[1] == part ? 1 : slot_is[2] == part ? 2 : slot_is[1] == keep ? 2 : 1;
    uint8_t *m = s == 0 ? slot_body : s == 3 ? slot_arms : slot_head[s - 1]; if (slot_is[s] != part) { slot_is[s] = part; unlz(z + t[part].off, m); } return m;
}
HOT static void foe_blit(const uint8_t *p, const FoePart *t, int dx, int dy, const uint16_t *pal, int half)
{
    int x = t->x + dx, y = t->y + dy, w = t->w, x0 = x < 0 ? -x : 0, x1 = x + w > FOE_W ? FOE_W - x : w;
    for (int j = 0; j < t->h; j++, p += w) {
        if ((unsigned)(y + j) >= FOE_H) continue; uint16_t *d = foe_px + (y + j) * FOE_W + x + x0; const uint8_t *s = p + x0, *e = p + x1;
        if (half) for (; s < e; s++, d++) { int q = *s; if (q) *d = *d ? (((pal[q] & 0x7BDE) + (*d & 0x7BDE)) >> 1 | 0x8000) : pal[q]; }
        else for (; s < e; s++, d++) { int q = *s; if (q) *d = pal[q]; }
    }
}
static int logo_in; const uint16_t *logo_pic(void) { if (!logo_in) { logo_in = 1; unlz(z_logo, (uint8_t *)foe_px); } return foe_px; } // never seen together with an opponent, so it borrows the memory
void foe_compose(const FoeShow *s)
{
    logo_in = 0;
    static const uint8_t *const Z[] = {FOE_LIST}; const uint8_t *z = Z[s->id]; const FoePart *t = (const FoePart *)z; static uint16_t pal[256];
    if (foe_is != s->id) { foe_is = s->id; for (int i = 0; i < 4; i++) slot_is[i] = -1; unlz(z + *(const uint32_t *)(z + 116), foe_pal); }
    memset(foe_px, 0, sizeof foe_px); if (s->burn >= 60) return; relight(foe_pal, 4, 256, &s->li, pal);
    foe_blit(foe_part(0, 0), &t[0], 0, 0, pal, 0); int a = 1 + s->from, b = 1 + s->head;
    if (s->blend) { foe_blit(foe_part(a, b), &t[a], s->hx, s->hy, pal, 0); foe_blit(foe_part(b, a), &t[b], s->hx, s->hy, pal, 1); } else foe_blit(foe_part(b, b), &t[b], s->hx, s->hy, pal, 0);
    foe_blit(foe_part(8 + s->arms, 0), &t[8 + s->arms], s->ax, s->ay, pal, 0);
    if (s->burn) { // eaten by fire from the table upwards
        int line = FOE_H + 6 - s->burn * 3; // below this: gone
        for (int y = 0; y < FOE_H; y++) { uint16_t *d = foe_px + y * FOE_W; int k = line - y; if (k < -34) { memset(d, 0, FOE_W * 2); continue; } if (k > 24) continue;
            for (int x = 0; x < FOE_W; x++) if (d[x]) { int n = k + (int)((x / 2 * 73856093u ^ y / 2 * 19349663u) >> 9 & 15) + (int)((x / 7 * 83492791u ^ y / 9 * 2971215073u) >> 11 & 15); if (n < 0) d[x] = 0; else if (n < 4) d[x] = RGB(31, 28, 14); else if (n < 9) d[x] = RGB(30, 13, 2); else if (n < 22) d[x] = blend(d[x], RGB(4, 1, 1), 24); } }
    }
}

// ---------------------------------------------------------------- pictures
HOT void g_spin(FB f, const uint16_t *p, int w, int h, int cx, int cy, int ang, int sx, int sy)
{
    if (sx < 12 || sy < 12) return;
    if (!(ang & 1023) && sx == 256 && sy == 256) { g_img(f, p, w, h, cx - w / 2, cy - h / 2); return; }
    int s = isin(ang), c = icos(ang), as = s < 0 ? -s : s, ac = c < 0 ? -c : c, hw = (((w * sx >> 8) * ac + (h * sy >> 8) * as) >> 9) + 1, hh = (((w * sx >> 8) * as + (h * sy >> 8) * ac) >> 9) + 1;
    int x0 = cx - hw, x1 = cx + hw, y0 = cy - hh, y1 = cy + hh; if (x0 < g_x0) x0 = g_x0; if (x1 > g_x1) x1 = g_x1; if (y0 < g_y0) y0 = g_y0; if (y1 > g_y1) y1 = g_y1; if (x0 >= x1) return;
    int ix = 65536 / sx, iy = 65536 / sy, ux = c * ix, uy = s * ix, vx = -s * iy, vy = c * iy; // 16 bit fraction, steps in the picture per pixel on the screen
    unsigned W = w, HH = h;
    for (int y = y0; y < y1; y++) {
        int dx = x0 - cx, dy = y - cy, u = ux * dx + uy * dy + (w << 15) + ux / 2, v = vx * dx + vy * dy + (h << 15) + vy / 2; uint16_t *d = f + y * SCR_W + x0, *e = f + y * SCR_W + x1;
        while (d < e && ((unsigned)(u >> 16) >= W || (unsigned)(v >> 16) >= HH)) { d++; u += ux; v += vx; }
        for (; d < e && (unsigned)(u >> 16) < W && (unsigned)(v >> 16) < HH; d++, u += ux, v += vx) { uint16_t q = p[(v >> 16) * w + (u >> 16)]; if (q) *d = q; }
    }
}
void g_blit(uint16_t *d, int dw, int dh, const uint16_t *p, int w, int h, int x, int y) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) if (p[j * w + i] && (unsigned)(x + i) < (unsigned)dw && (unsigned)(y + j) < (unsigned)dh) d[(y + j) * dw + x + i] = p[j * w + i]; }
static void unpack_icon(const uint8_t *z, int count, int id, uint16_t *o, int n)
{
    static uint16_t tmp[256 + 2048 + 8]; unlz(z + count * 4 + ((const uint32_t *)z)[id], (uint8_t *)tmp); const uint16_t *pal = tmp + 1; const uint8_t *p = (const uint8_t *)(tmp + 1 + tmp[0]); for (int i = 0; i < n; i++) o[i] = pal[p[i]];
}
const uint16_t *big_face(int id)
{
    static uint16_t mem[4][4096]; static int16_t who[4]; static int next; for (int i = 0; i < 4; i++) if (who[i] == id + 1) return mem[i];
    int k = next; next = (next + 1) % 4; who[k] = id + 1; unpack_icon(z_bosses, SPR_B_COUNT, id, mem[k], 4096); return mem[k];
}
const uint16_t *icon(int kind, int id)
{
    static const uint8_t *const Z[] = {z_trinkets, 0, z_items, z_moons}, N[] = {SPR_T_COUNT, 0, SPR_I_COUNT, 12}; static uint16_t mem[24][1024]; static int16_t who[24]; static int next; int w = kind << 8 | id; w++;
    for (int i = 0; i < 24; i++) if (who[i] == w) return mem[i];
    int k = next; next = (next + 1) % 24; who[k] = w; if (kind != IC_BOSS) { unpack_icon(Z[kind], N[kind], id, mem[k], 1024); return mem[k]; }
    const uint16_t *p = big_face(id); for (int i = 0; i < 1024; i++) { const uint16_t *q = p + (i >> 5) * 128 + (i & 31) * 2; int c[4] = {q[0], q[1], q[64], q[65]}, n = 0, r = 0, g = 0, b = 0; for (int j = 0; j < 4; j++) if (c[j]) { n++; r += c[j] & 31; g += c[j] >> 5 & 31; b += c[j] >> 10 & 31; } mem[k][i] = n > 1 ? RGB(r / n, g / n, b / n) : 0; }
    return mem[k];
}

// ---------------------------------------------------------------- letters
static const uint8_t *const FT[] = {ram_f12, ram_f20, ram_f34};
int t_width(int font, const char *s) { const uint16_t *h = (const uint16_t *)FT[font]; int w = 0; for (; *s; s++) { int c = (uint8_t)*s - 32; if (c >= 0 && c < 95) w += h[5 + c * 4]; } return w; }
static uint16_t dark(uint16_t c, int k) { int r = (c & 31) * k >> 5, g = (c >> 5 & 31) * k >> 5, b = (c >> 10 & 31) * k >> 5; return RGB(r, g, b); }
HOT static void glyph(FB f, const uint8_t *g, int w, int h, int x, int y, uint16_t (*lut)[9])
{
    int x0 = x < g_x0 ? g_x0 - x : 0, x1 = x + w > g_x1 ? g_x1 - x : w;
    if (x0 >= x1) return;
    for (int j = 0; j < h; j++, g += w) { if (y + j < g_y0 || y + j >= g_y1) continue; uint16_t *d = f + (y + j) * SCR_W + x; const uint16_t *l = lut[j]; for (int i = x0; i < x1; i++) if (g[i]) d[i] = l[g[i]]; }
}
void t_draw(FB f, int font, int x, int y, const char *s, uint16_t c)
{
    const uint16_t *h = (const uint16_t *)FT[font]; const uint8_t *px = FT[font] + 768; int H = h[0], ow = h[1], cap = h[2]; static struct { uint32_t key; uint16_t l[48][9]; } kept[12]; static int turn; if (y - ow >= g_y1 || y - ow + H <= g_y0) return; // nothing to see
    uint32_t key = c | font << 16 | 1 << 20; int q0 = 0; while (q0 < 12 && kept[q0].key != key) q0++;
    int fresh = q0 == 12; if (fresh) { q0 = turn; turn = (turn + 1) % 12; kept[q0].key = key; } uint16_t (*lut)[9] = kept[q0].l;
    uint16_t lite = blend(c, RGB(31, 31, 29), font ? 15 : 8), low = blend(dark(c, 20), RGB(10, 1, 6), 5), ol = RGB(2, 1, 3);
    for (int j = 0; j < H && fresh; j++) { // light from above, a hard edge in the middle like polished metal
        int k = (j - ow) * 32 / cap; k = k < 0 ? 0 : k > 32 ? 32 : k; uint16_t q = font ? k < 15 ? blend(lite, c, k * 2) : blend(c, low, (k - 13) * 5 / 4) : blend(lite, c, k); lut[j][0] = 0; lut[j][1] = ol;
        for (int i = 1; i < 8; i++) lut[j][i + 1] = blend(ol, q, i * 32 / 7);
    }
    for (; *s; s++) { int i = (uint8_t)*s - 32; if (i < 0 || i > 94) continue; const uint16_t *e = h + 4 + i * 4; glyph(f, px + (e[2] | e[3] << 16), e[0], H, x - ow, y - ow, lut); x += e[1]; }
}
void t_center(FB f, int font, int cx, int y, const char *s, uint16_t c) { t_draw(f, font, cx - t_width(font, s) / 2, y, s, c); }
void t_fit(FB f, int font, int cx, int y, int w, const char *s, uint16_t c)
{
    while (font > F12 && t_width(font, s) > w) font--;
    if (t_width(font, s) <= w) { t_center(f, font, cx, y - ((const uint16_t *)FT[font])[2] / 2, s, c); return; }
    g_text_outline(f, cx - g_textw(s, 1) / 2, y - 3, s, c, RGB(2, 1, 3), 1);
}

// ---------------------------------------------------------------- plates
static const uint16_t INKY = RGB(2, 1, 3);
static void rim_rows(FB f, int x, int y, int w, int h, int r, uint16_t a, uint16_t b);
static const uint8_t IN[7][6] = {{0}, {1}, {2, 1}, {3, 1, 1}, {4, 2, 1, 1}, {5, 3, 2, 1, 1}, {6, 4, 3, 2, 1, 1}};
static void shade_rows(FB f, int x, int y, int w, int h, int r, uint16_t a, uint16_t b) // rounded, from a (top) to b
{
    if (h < 1 || w < 1 || x >= g_x1 || x + w <= g_x0 || y >= g_y1 || y + h <= g_y0) return; if (r > 6) r = 6; if (r * 2 > h) r = h / 2;
    for (int j = 0; j < h; j++) { int q = j < r ? IN[r][j] : j >= h - r ? IN[r][h - 1 - j] : 0; g_fill(f, x + q, y + j, w - 2 * q, 1, blend(a, b, h > 1 ? j * 32 / (h - 1) : 0)); }
}
static void rim_rows(FB f, int x, int y, int w, int h, int r, uint16_t a, uint16_t b) // the same, but only the edge: something else covers the middle
{
    if (h < 1 || w < 1 || x >= g_x1 || x + w <= g_x0 || y >= g_y1 || y + h <= g_y0) return; if (r > 6) r = 6; if (r * 2 > h) r = h / 2; int e = r > 2 ? r : 2;
    for (int j = 0; j < h; j++) { uint16_t c = a == b ? a : blend(a, b, h > 1 ? j * 32 / (h - 1) : 0); if (j < e || j >= h - e) { int q = j < r ? IN[r][j] : j >= h - r ? IN[r][h - 1 - j] : 0; g_fill(f, x + q, y + j, w - 2 * q, 1, c); } else { g_pixel(f, x, y + j, c); g_pixel(f, x + w - 1, y + j, c); } }
}
void p_panel(FB f, int x, int y, int w, int h, uint16_t c)
{
    int r = h > 20 && w > 24 ? 5 : 4; uint16_t hi = RGB(23, 16, 9), lo = RGB(9, 5, 5);
    rim_rows(f, x, y, w, h + 1, r, INKY, INKY); rim_rows(f, x + 1, y + 1, w - 2, h - 2, r - 1, hi, lo); rim_rows(f, x + 2, y + 2, w - 4, h - 4, r - 2, INKY, INKY);
    shade_rows(f, x + 3, y + 3, w - 6, h - 6, r - 3, blend(c, RGB(31, 26, 28), 4), dark(c, 22)); g_fill(f, x + 4, y + 3, w - 8, 1, blend(c, RGB(31, 26, 28), 9));
    if (h > 30 && w > 40) for (int i = 0; i < 4; i++) { // studs
        int a = i & 1 ? x + w - 5 : x + 3, b = i & 2 ? y + h - 5 : y + 3; g_fill(f, a - 1, b - 1, 4, 4, INKY); g_fill(f, a, b, 2, 2, RGB(26, 18, 9)); g_fill(f, a, b, 1, 1, RGB(31, 28, 19)); }
}
void p_button(FB f, int x, int y, int w, int h, uint16_t c, int down, int on)
{
    int r = h > 18 ? 5 : 3, big = h > 21; if (!on) c = RGB(9, 8, 11); uint16_t rim = on ? RGB(28, 20, 9) : RGB(12, 11, 13), rim2 = on ? RGB(13, 7, 4) : RGB(6, 5, 7);
    if (!down) shade_rows(f, x, y + h - r - 1, w, r + 4, r, INKY, INKY);
    y += down * 2; rim_rows(f, x, y, w, h, r, INKY, INKY); if (big) { rim_rows(f, x + 1, y + 1, w - 2, h - 2, r - 1, rim, rim2); rim_rows(f, x + 2, y + 2, w - 4, h - 4, r - 2, INKY, INKY); }
    int m = big ? 3 : 1; uint16_t a = blend(c, RGB(31, 31, 31), down ? 0 : 7), b = dark(c, down ? 17 : 20); int hh = h - 2 * m; if (r - m < 0) r = m;
    shade_rows(f, x + m, y + m, w - 2 * m, hh, r - m, a, b); g_fill(f, x + m + 1, y + m + (big ? 1 : 0), w - 2 * m - 2, 1, blend(c, RGB(31, 31, 31), on ? 15 : 5)); if (big) g_fill(f, x + m + 1, y + h - m - 1, w - 2 * m - 2, 1, dark(c, 13));
}
void p_window(FB f, int x, int y, int w, int h, uint16_t top, uint16_t bottom)
{
    rim_rows(f, x, y, w, h, 4, INKY, RGB(15, 10, 7)); shade_rows(f, x + 1, y + 1, w - 2, h - 2, 3, top, bottom); g_fill(f, x + 3, y + 1, w - 6, 1, dark(top, 16)); g_fill(f, x + 2, y + 2, w - 4, 1, dark(top, 24));
}
void p_bar(FB f, int x, int y, int w, int h, int part, int lost, uint16_t c)
{
    shade_rows(f, x, y, w, h, 3, INKY, INKY); shade_rows(f, x + 1, y + 1, w - 2, h - 2, 2, RGB(25, 17, 9), RGB(10, 6, 5)); g_fill(f, x + 2, y + 2, w - 4, h - 4, RGB(4, 2, 4));
    int a = (w - 4) * part >> 8, b = (w - 4) * (part + lost) >> 8; if (part && !a) a = 1; if (b > w - 4) b = w - 4;
    if (b > a) g_fill(f, x + 2 + a, y + 2, b - a, h - 4, RGB(31, 27, 20));
    for (int j = 0; j < h - 4 && a > 0; j++) g_fill(f, x + 2, y + 2 + j, a, 1, j == 0 ? blend(c, RGB(31, 31, 31), 12) : blend(c, RGB(6, 0, 4), j * 14 / (h - 4)));
}

// ---------------------------------------------------------------- fire
enum { FX = 68, FY = 30 }; static uint8_t heat[FY][FX]; static uint32_t fr = 12345;
HOT void fire_step(int power) // 0..256
{
    static uint8_t src[FX / 4 + 1]; fr = fr * 1664525u + 1013904223u; src[(fr >> 20) % (FX / 4 + 1)] = fr >> 28 & 1 ? 215 : 60 + (fr >> 12 & 127); // a few hot spots that jump around make tongues
    for (int x = 0; x < FX; x++) heat[FY - 1][x] = (src[x / 4] * (4 - x % 4) + src[(x / 4 + 1) % (FX / 4 + 1)] * (x % 4)) / 4 * power >> 8;
    for (int y = 0; y < FY - 1; y++) for (int x = 0; x < FX; x++) {
        fr = fr * 1664525u + 1013904223u; int k = fr >> 24, q = x + (k & 3) - 1 - (k >> 7 & 1); q = q < 0 ? 0 : q >= FX ? FX - 1 : q; int v = heat[y + 1][q] - 3 - (k >> 3 & 15); heat[y][x] = v < 0 ? 0 : v;
    }
}
HOT void fire_draw(FB f, int x, int y)
{
    static uint16_t ramp[24]; if (!ramp[1]) for (int i = 1; i < 24; i++) ramp[i] = i < 5 ? RGB(8 + i * 4, i, 2) : i < 13 ? RGB(28 + (i > 8) * 3, 4 + (i - 5) * 3 / 2, 2) : i < 19 ? RGB(31, 16 + (i - 13) * 2, 3 + (i - 13)) : RGB(31, 29, 12 + (i - 18) * 3);
    for (int j = 0; j < FY; j++) { int yy = y - FY + j; if (yy < g_y0 || yy >= g_y1 || x < g_x0) continue; uint16_t *d = f + yy * SCR_W + x; for (int i = 0; i < FX; i++) { int h = heat[j][i] >> 3; if (h > 1) d[i] = ramp[h > 23 ? 23 : h]; } }
}
