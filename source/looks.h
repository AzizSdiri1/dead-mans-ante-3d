// What the game is painted with: unpacked art, letters, turning pictures, panels, fire, and what lies behind the drawing (scene, fog, sprites).
#pragma once
#include "gfx.h"
enum { CW = 34, CH = 46, FW = 34, FH = 42 };
enum { SP_CARDSHADE, SP_SHADE, SP_FLAME, SP_DUST = 8, SP_TWINKLE = 11, SP_SPLINTER = 15, SP_KINDS = 18 };
enum { SF_BLEND = 1, SF_FRONT = 2 };                                       // see-through; in front of the drawing
typedef struct { int16_t x, y, ang; uint16_t sx, sy; uint8_t shape, flags, pal; } Spr; // x, y: the centre; ang: 1024 = a full turn; sx, sy: 256 = normal
typedef struct { int bg, fog, fog_x, fog_y, slide_x, slide_y, n; Spr s[64]; uint16_t pal[256]; // slide: how far the drawing is moved right / down
    int foe, foe_new, foe_x, foe_y, foe_sx, foe_sy, foe_ang; } Layer;       // the opponent (top screen): shown, picture changed; where the point FOE_PX, FOE_PY of it goes, size, angle
enum { BG_BLANK = 128, BG_FOG = 768, BG_HEAD = 4 + 2304 };                 // tile numbers in video memory; where the map starts in an unpacked scene
void game_layers(int scr, Layer *l);                                       // once per picture and screen (0 top, 1 bottom)
void looks_init(void);
const uint8_t *look_scene(int scr, int bg);                                // unpacks a scene: count, two palettes, map, tiles (there is room for one)
typedef struct { int16_t g[4][3]; } Light;                                // how strong each group of lights is (left candles, right candles, night, own glow) in red, green, blue; 256 = normal
void look_light(int scr, int bg, uint16_t *pal, const Light *li);          // the colours of a scene in this light
// The opponents: painted in layers (body, 7 heads, 3 pairs of arms) that are put together and lit here
enum { FOE_W = 176, FOE_H = 152, FOE_PX = 88, FOE_PY = 138 };              // size of the picture; the point at the edge of the table it grows and turns around
enum { HD_REST, HD_TALK, HD_LEFT, HD_RIGHT, HD_DOWN, HD_LAUGH, HD_HURT }; enum { AR_CARDS, AR_SLAM, AR_RAISE };
typedef struct { int id, head, from, blend, arms, hx, hy, ax, ay, burn; Light li; } FoeShow; // blend: halfway between the heads "from" and "head"; h, a: offsets; burn 0..60
extern uint16_t foe_px[FOE_W * FOE_H]; void foe_compose(const FoeShow *s); const uint16_t *logo_pic(void);
extern const uint8_t *art_sprites; extern const uint16_t *art_cards, *art_backs, *art_frames;
enum { IC_TRINKET, IC_BOSS, IC_ITEM, IC_MOON };
const uint16_t *icon(int kind, int id);                                    // 32x32, unpacked when needed; the last 24 are kept
extern const uint8_t *art_card_px;

int isin(int a); static inline int icos(int a) { return isin(a + 256); }   // 1024 = a full turn, result -256..256
int ease(int t, int n);                                                    // 256 -> 0 while t goes 0..n, slowing down
int spring(int t, int n);                                                  // 0 -> 256 with a little too much on the way
void g_spin(FB f, const uint16_t *p, int w, int h, int cx, int cy, int ang, int sx, int sy); // turned and scaled around its centre
void g_blit(uint16_t *d, int dw, int dh, const uint16_t *p, int w, int h, int x, int y); // onto another picture
const uint16_t *big_face(int id);                                          // portrait of an opponent, 64x64, the last few are kept

enum { F12, F20, F34 };
int t_width(int font, const char *s);
void t_draw(FB f, int font, int x, int y, const char *s, uint16_t c);      // outlined and shaded letters, y = top of the capitals
void t_center(FB f, int font, int cx, int y, const char *s, uint16_t c);
void t_fit(FB f, int font, int cx, int y, int w, const char *s, uint16_t c); // takes a smaller font when it is too wide; y = middle of the letters

void p_panel(FB f, int x, int y, int w, int h, uint16_t c);                // dark plate with a bronze rim
void p_button(FB f, int x, int y, int w, int h, uint16_t c, int down, int on);
void p_window(FB f, int x, int y, int w, int h, uint16_t top, uint16_t bottom); // sunk in, for portraits
void p_bar(FB f, int x, int y, int w, int h, int part, int lost, uint16_t c); // part, lost: 0..256
void fire_step(int power); void fire_draw(FB f, int x, int y);             // 68x26 flames, x, y = lower left corner
