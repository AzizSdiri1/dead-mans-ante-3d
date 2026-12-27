// Paints the backgrounds: a small path tracer for scenes made of distance functions. PC only, run by tools/scenes.py.
// usage: scene NAME SAMPLES OUT   writes 3 light groups x 192 x 256 x 3 floats and prints where the candle flames are.
//        scene foe:NAME:LAYER:POSE SAMPLES OUT   one layer of an opponent (foes.c): 152 x 176 x (4 light groups x 3, coverage); prints where the eyes are.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef struct { float x, y, z; } V;
#define V(a, b, c) ((V){a, b, c})
static inline V add(V a, V b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); } static inline V sub(V a, V b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
static inline V mul(V a, float k) { return V(a.x * k, a.y * k, a.z * k); } static inline V had(V a, V b) { return V(a.x * b.x, a.y * b.y, a.z * b.z); }
static inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; } static inline float len(V a) { return sqrtf(dot(a, a)); } static inline V nor(V a) { return mul(a, 1 / (len(a) + 1e-9f)); }
static inline V cross(V a, V b) { return V(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static inline float mx(float a, float b) { return a > b ? a : b; } static inline float mn(float a, float b) { return a < b ? a : b; } static inline float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
static inline float ss(float a, float b, float x) { x = cl((x - a) / (b - a), 0, 1); return x * x * (3 - 2 * x); } static inline float mix(float a, float b, float t) { return a + (b - a) * t; }
static inline V vmix(V a, V b, float t) { return add(mul(a, 1 - t), mul(b, t)); }
static inline float smin(float a, float b, float k) { float h = mx(k - fabsf(a - b), 0) / k; return mn(a, b) - h * h * k * .25f; } static inline float smax(float a, float b, float k) { return -smin(-a, -b, k); }
static inline V ry(V p, float a) { float c = cosf(a), s = sinf(a); return V(c * p.x + s * p.z, p.y, -s * p.x + c * p.z); } static inline V rz(V p, float a) { float c = cosf(a), s = sinf(a); return V(c * p.x + s * p.y, -s * p.x + c * p.y, p.z); }
static inline V rx(V p, float a) { float c = cosf(a), s = sinf(a); return V(p.x, c * p.y + s * p.z, -s * p.y + c * p.z); }
static inline float hsh(int x, int y, int z) { uint32_t h = x * 374761393u + y * 668265263u + z * 2147483647u; h = (h ^ h >> 13) * 1274126177u; return ((h ^ h >> 16) & 0xFFFFFF) / 16777216.f; }
static float ns(V p) { int x = floorf(p.x), y = floorf(p.y), z = floorf(p.z); float a = p.x - x, b = p.y - y, c = p.z - z; a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b); c = c * c * (3 - 2 * c);
    return mix(mix(mix(hsh(x, y, z), hsh(x + 1, y, z), a), mix(hsh(x, y + 1, z), hsh(x + 1, y + 1, z), a), b), mix(mix(hsh(x, y, z + 1), hsh(x + 1, y, z + 1), a), mix(hsh(x, y + 1, z + 1), hsh(x + 1, y + 1, z + 1), a), b), c); }
static float fbm(V p) { return ns(p) * .5f + ns(mul(p, 2.03f)) * .27f + ns(mul(p, 4.1f)) * .15f + ns(mul(p, 8.3f)) * .08f; }
// shapes
static inline float sph(V p, float r) { return len(p) - r; }
static inline float ell(V p, float a, float b, float c) { V q = V(p.x / a, p.y / b, p.z / c), g = V(q.x / a, q.y / b, q.z / c); float k = len(q); return k * (k - 1) / (len(g) + 1e-6f); }
static inline float box(V p, float a, float b, float c, float r) { V q = V(fabsf(p.x) - a + r, fabsf(p.y) - b + r, fabsf(p.z) - c + r); return len(V(mx(q.x, 0), mx(q.y, 0), mx(q.z, 0))) + mn(mx(q.x, mx(q.y, q.z)), 0) - r; }
static inline float cap(V p, V a, V b, float r, float r2) { V pa = sub(p, a), ba = sub(b, a); float h = cl(dot(pa, ba) / dot(ba, ba), 0, 1); return len(sub(pa, mul(ba, h))) - mix(r, r2, h); }
static inline float cyl(V p, float r, float h, float e) { float a = hypotf(p.x, p.z) - r + e, b = fabsf(p.y) - h + e; return mn(mx(a, b), 0) + hypotf(mx(a, 0), mx(b, 0)) - e; } // y axis
static float skull(V p, int jaw) // about 1.9 high, looks towards +z
{
    p.x = fabsf(p.x); float d = ell(sub(p, V(0, .35f, -.12f)), .76f, .74f, .95f);
    d = smin(d, ell(sub(p, V(0, -.12f, .38f)), .54f, .52f, .46f), .3f); d = smin(d, ell(sub(p, V(.46f, -.2f, .42f)), .2f, .13f, .26f), .14f);
    d = smin(d, ell(sub(p, V(.28f, .22f, .78f)), .28f, .09f, .12f), .12f);
    d = smin(d, ell(sub(p, V(0, -.58f, .5f)), .33f, .26f, .33f), .16f); d = smax(d, -ell(sub(p, V(.92f, .02f, .32f)), .28f, .4f, .4f), .2f);
    d = smax(d, -ell(sub(p, V(.285f, -.02f, .86f)), .225f, .2f, .36f), .08f); d = smax(d, -ell(sub(rz(p, -.25f), V(.03f, -.36f, .92f)), .07f, .16f, .22f), .05f);
    if (d < .3f && p.y < -.6f) { float g = fabsf(fmodf(p.x + .055f, .11f) - .055f); d = mx(d, -(mx(g - .012f, -(p.y + .66f)) < 0 && p.z > .3f ? .03f : -1)); }
    d = mx(d, -(p.y + .84f)); if (!jaw) return d;
    float j = ell(sub(p, V(0, -1.02f, .36f)), .37f, .2f, .37f); j = smax(j, -ell(sub(p, V(0, -.86f, .1f)), .27f, .3f, .4f), .06f); j = smin(j, cap(p, V(.52f, -.35f, 0), V(.36f, -1.0f, .2f), .09f, .1f), .12f); j = mx(j, p.y + .88f - (p.x > .34f ? .6f : 0));
    if (j < .2f && p.y > -1.f && p.x < .34f) { float g = fabsf(fmodf(p.x + .055f, .11f) - .055f); if (g < .012f) j += .03f; }
    return mn(d, j);
}
static float emblem(float x, float y) // flat skull and crossed bones, 0..1
{
    float ax = fabsf(x), d = mn(hypotf(ax / .82f, (y - .32f) / .8f) - .9f, mx(ax - .42f, fabsf(y + .5f) - .42f)), k = ss(.03f, -.03f, d); k *= ss(-.02f, .04f, hypotf(ax - .32f, y - .12f) - .21f) * ss(-.01f, .03f, mx(ax * 1.6f + (y + .22f) - .06f, -(y + .4f))); if (y < -.55f) k *= ss(.012f, .035f, fabsf(fmodf(ax + .11f, .22f) - .11f)); k *= ss(.015f, .04f, fabsf(y + .56f));
    V p = V(ax, y, 0); float b = mn(mn(cap(p, V(0, -.95f, 0), V(1.25f, -.25f, 0), .07f, .07f), cap(p, V(0, -.95f, 0), V(1.25f, -1.65f, 0), .07f, .07f)), mn(mn(sph(sub(p, V(1.3f, -.13f, 0)), .13f), sph(sub(p, V(1.4f, -.3f, 0)), .13f)), mn(sph(sub(p, V(1.3f, -1.77f, 0)), .13f), sph(sub(p, V(1.4f, -1.6f, 0)), .13f)))); return mx(k, d > .07f ? ss(.02f, -.02f, b) : 0);
}
static float bricks(float u, float v, float w, float h, float *id) { float r = floorf(v / h); u += r * w * .5f + hsh(r, 3, 1) * w * .3f; float c = floorf(u / w); *id = hsh(c, r, 7); float a = u - c * w, b = v - r * h; return mn(mn(a, w - a), mn(b, h - b)); }
// ---------------------------------------------------------------- scenes
enum { M_STONE, M_WOOD, M_FELT, M_CLOTH, M_BONE, M_GOLD, M_WAX, M_CARD, M_IRON, M_GLASS, M_BOOK, M_DIRT, M_ROBE, M_EMIT, M_WICK, M_BARK, M_RUNNER, M_CARVE, M_SKY, M_GLOW, M_CARD2 };
enum { S_TITLE, S_ROOM, S_FELT, S_FELT2, S_SHOP, S_COUNTER, S_STONE, S_GRAVE, S_KING, S_QUEEN, S_JACK, S_SKULL, S_DEN, S_FOE };
static const char *const NAME[] = {"title", "room", "felt", "felt2", "shop", "counter", "stone", "grave", "king", "queen", "jack", "skull", "den", "foe"};
static int S; typedef struct { float d; int m; float id; V q; } H; static __thread V cq; // q: where the texture is looked up
typedef struct { V p; float r; V c; int g, flame; } L; static L Li[24]; static int Ln;
static V cam, look; static float fov, offx, offy, haze; static V hazec;
typedef struct { V p; float h, r; } Cn; static Cn cn[16]; static int cnn;
#define U(dd, mm, ii) do { float q_ = (dd); if (q_ < h.d) { h.d = q_; h.m = mm; h.id = ii; h.q = cq; } } while (0)
static void candle(float x, float y, float z, float hh, float r, int g, float pw) { cn[cnn++] = (Cn){V(x, y, z), hh, r}; Li[Ln++] = (L){V(x, y + hh + r * 1.5f + .035f, z), .035f, mul(V(1, .5f, .17f), pw), g, 1}; }
static H wall(H h, V p, float z, float bw, float bh) { if (p.z - z > .3f) { U(p.z - z - .12f, M_STONE, 0); return h; } float id, e = bricks(p.x, p.y, bw, bh, &id); U((p.z - z - .05f * ss(0, .05f, e) - id * .035f - .04f * fbm(mul(p, 5))) * .7f, M_STONE, id); return h; }
static H coins(H h, V p, float x, float z, int n, float r, int seed) { V q = sub(p, V(x, 0, z)); if (len(q) - .3f > h.d) return h; for (int i = 0; i < n; i++) { V c = sub(q, V((hsh(i, seed, 1) - .5f) * r * .35f, r * .1f + i * r * .2f, (hsh(i, seed, 2) - .5f) * r * .35f)); U(cyl(c, r, r * .09f, r * .04f), M_GOLD, hsh(i, seed, 5)); } return h; }
static H ossuary(H h, V p, float x, float y0, float z, int nx, int ny, float s) // shelves full of skulls
{
    for (int j = 0; j < ny; j++) { float yy = y0 + j * s * 2.35f; U(box(sub(p, V(x, yy - s * 1.02f, z)), nx * s * .95f, s * .1f, s * 1.2f, .02f), M_STONE, .4f); }
    V q = sub(p, V(x, y0, z)); float bd = box(sub(q, V(0, (ny - 1) * s * 1.175f, 0)), nx * s, ny * s * 1.3f, s * 1.3f, 0); if (bd > .12f) { U(bd, M_BONE, .5f); return h; }
    float pit = s * 1.75f, i = roundf(q.x / pit + (nx - 1) * .5f), j = roundf(q.y / (s * 2.35f)); i = cl(i, 0, nx - 1); j = cl(j, 0, ny - 1);
    float k = hsh(i, j, (int)(x * 10) + 90); V c = sub(q, V((i - (nx - 1) * .5f) * pit, j * s * 2.35f, (k - .5f) * s * .3f)); c = ry(c, (hsh(i, j, 5) - .5f) * 1.1f); c = rz(c, (k - .5f) * .3f); float f = s * (.93f + k * .1f); U(skull(mul(c, 1 / f), 0) * f * .8f, M_BONE, k); return h;
}
#include "foes.c"
static __thread int hit_layer;
static H map(V p)
{
    H h = {1e9f, 0, 0}; cq = p; if (S >= S_DEN) hit_layer = 1;
    for (int i = 0; i < cnn && vis & 1; i++) { V q = sub(p, cn[i].p); float b = hypotf(q.x, q.z) - cn[i].r * 2; if (b > h.d) continue; float a = atan2f(q.z, q.x), d = cyl(sub(q, V(0, cn[i].h / 2, 0)), cn[i].r * (1 + .12f * sinf(a * 3 + i) * ss(0, 1, q.y / cn[i].h)), cn[i].h / 2, .02f);
        d = smax(d, -sph(sub(q, V(0, cn[i].h + cn[i].r * .5f, 0)), cn[i].r * .8f), .02f);
        d = smin(d, cap(q, V(cn[i].r * .95f * cosf(i), cn[i].h * .9f, cn[i].r * .95f * sinf(i + 1.f)), V(cn[i].r * cosf(i), cn[i].h * .35f, cn[i].r * sinf(i + 1.f)), .018f, .03f), .04f); d = smin(d, cyl(q, cn[i].r * 1.6f + .02f * sinf(a * 4 + i), .025f, .02f), .05f);
        U(d, M_WAX, hsh(i, 1, 1)); U(cap(q, V(0, cn[i].h - .02f, 0), V(.004f, cn[i].h + .05f, 0), .008f, .006f), M_WICK, 0); }
    switch (S) {
    case S_KING: case S_QUEEN: case S_JACK: case S_SKULL: {
        U(skull(p, 1) * .8f, M_BONE, .6f);
        if (S == S_KING) { float a = atan2f(p.x, p.z), r = hypotf(p.x, p.z + .1f), top = 1.15f + .42f * powf(fabsf(cosf(a * 4)), 1.5f); U(mx(mx(fabsf(r - .8f - (p.y - .7f) * .12f) - .05f, -(p.y - .62f)), p.y - top) * .6f, M_GOLD, .5f); U(fabsf(hypotf(r - .84f, p.y - .72f)) - .07f, M_GOLD, .8f); for (int i = 0; i < 8; i++) { float b = i * .785398f; U(sph(sub(p, V(.93f * sinf(b), 1.6f, .93f * cosf(b) - .1f)), .1f), M_GOLD, 1); } 
            U(ell(sub(p, V(0, -1.75f, -.1f)), 1.25f, .5f, .7f) * .8f, M_ROBE, .5f); }
        if (S == S_QUEEN) { V q = p; float r = hypotf(p.x, p.y - .3f); U(mx(fabsf(ell(sub(p, V(0, .1f, -.25f)), 1.0f, 1.15f, 1.0f)) - .05f, p.z - .25f + p.y * .1f) * .7f, M_ROBE, .5f); q.x = fabsf(q.x); U(smin(ell(sub(q, V(.85f, -.9f, -.2f)), .3f, 1.0f, .35f), ell(sub(q, V(1.0f, -1.7f, -.2f)), .4f, .6f, .4f), .3f), M_ROBE, .5f);
            U(mx(fabsf(hypotf(r - .98f, p.z - .1f)) - .06f, -(p.y - .75f)), M_GOLD, .7f); for (int i = -2; i <= 2; i++) { float b = i * .3f; U(ell(rz(sub(p, V(1.12f * sinf(b), .3f + 1.12f * cosf(b), .15f)), b), .07f, .24f - .05f * abs(i), .07f), M_GOLD, 1); } U(sph(sub(p, V(0, 1.75f, .15f)), .11f), M_GLASS, .1f); }
        if (S == S_JACK) { V q = p; q.x = fabsf(q.x); float d = mx(fabsf(ell(sub(p, V(0, .2f, -.2f)), .95f, 1.0f, 1.0f)) - .06f, p.z - .3f + p.y * .2f); d = smin(d, cap(q, V(.35f, 1.0f, -.1f), V(1.05f, 1.45f, 0), .32f, .2f), .2f); d = smin(d, cap(q, V(1.05f, 1.45f, 0), V(1.5f, .95f, .1f), .2f, .07f), .15f); U(d * .75f, M_ROBE, p.x > 0); U(sph(sub(q, V(1.52f, .8f, .12f)), .16f), M_GOLD, 1);
            for (int i = -3; i <= 3; i++) U(ell(sub(p, V(i * .34f, -1.55f - .06f * (3 - abs(i)), .35f - .06f * abs(i))), .2f, .36f, .2f) * .8f, M_ROBE, i & 1); }
        break; }
    case S_DEN: case S_FOE: {
        if (vis & 1) { U(box(sub(p, V(0, -.10f, 1.5f + EDGE)), 3.2f, .10f, 1.5f, .02f), M_FELT, 0); U(box(sub(p, V(0, -.045f, EDGE)), 3.4f, .075f, .075f, .04f), M_WOOD, 0); }
        if (S == S_DEN && vis & 1) { V q = p; q.z -= 1.0f; U(p.y + 1.4f, M_STONE, .5f);
            { H k = {1e9f, 0, 0}; k = wall(k, q, -4.2f, .8f, .42f); float w = hypotf(q.x, mx(q.y - .95f, 0)) - 1.02f, bx = fabsf(q.x) - 2.55f, n = mx(fabsf(bx) - .95f, hypotf(mx(fabsf(bx), 0) * .7f, mx(q.y - 1.7f, 0)) - .7f); U(mx(mx(k.d, -w), -n), M_STONE, k.id); U(mx(fabsf(w - .06f) - .1f, fabsf(q.z + 4.05f) - .16f), M_STONE, .9f); U(q.z + 5.6f - .1f * fbm(mul(q, 3)), M_STONE, .2f); }
            h = ossuary(h, q, -2.52f, -.35f, -4.35f, 5, 5, .23f); h = ossuary(h, q, 2.52f, -.35f, -4.35f, 5, 5, .23f);
            { V k = V(fabsf(q.x) - 1.38f, q.y, q.z + 3.85f); U(cyl(sub(k, V(0, 1, 0)), .17f, 3, .02f) + .012f * cosf(atan2f(k.z, k.x) * 8), M_STONE, .7f); U(box(sub(k, V(0, 1.75f, 0)), .26f, .1f, .26f, .04f), M_STONE, .8f); }
            cq = p; h = coins(h, p, -.98f, .72f, 5, .07f, 1); h = coins(h, p, -.84f, .92f, 2, .07f, 2); h = coins(h, p, 1.0f, .80f, 6, .07f, 3); h = coins(h, p, .86f, 1.0f, 1, .07f, 4); h = coins(h, p, 1.16f, .66f, 3, .07f, 5); }
        float d0 = h.d; if (vis & 2) { h = foe_body(h, p); if (h.d < d0) { hit_layer = 2; d0 = h.d; } } if (vis & 4) { h = foe_head(h, p); if (h.d < d0) { hit_layer = 4; d0 = h.d; } } if (vis & 8) { h = foe_arms(h, p); if (h.d < d0) hit_layer = 8; } cq = p;
        break; }
    case S_TITLE: {
        U(p.y, M_FELT, 0); if (p.z > 1.35f) U(box(sub(p, V(0, .02f, 1.62f)), 4, .1f, .16f, .05f), M_WOOD, 0);
        { float w = hypotf(p.x, mx(p.y - 1.2f, 0)) - 1.02f; H k = {1e9f, 0, 0}; k = wall(k, p, -2.3f, .62f, .34f); float arch = mx(k.d, -w); U(arch, M_STONE, k.id); U(mx(fabsf(w) - .1f, fabsf(p.z + 2.22f) - .14f), M_STONE, .8f); // window
          float bar = mn(fabsf(p.x) - .035f, fabsf(fmodf(p.y + 20, .75f) - .3f) - .02f); bar = mn(bar, fabsf(fabsf(p.x) - .5f) - .02f); U(mx(mx(bar, w), fabsf(p.z + 2.35f) - .03f), M_IRON, 0); }
        { V q = V(fabsf(p.x) - 1.75f, p.y, p.z + 2.05f); U(cyl(sub(q, V(0, 1, 0)), .2f, 3, .02f) + .01f * cosf(atan2f(q.z, q.x) * 8), M_STONE, .6f); }
        V q = sub(p, V(0, .98f, -.35f)); // Death
        { float s = .275f; V k = rx(q, .1f); U(skull(mul(k, 1 / s), 1) * s * .8f, M_BONE, .7f); V e = V(fabsf(k.x) - .078f, k.y + .004f, k.z - .175f); U(sph(e, .022f), M_EMIT, 0); }
        { V k = sub(q, V(0, .04f, -.06f)); float a = atan2f(k.x, k.y); float o = ell(k, .43f, .55f, .47f), in = ell(sub(k, V(0, -.03f, .06f)), .36f, .46f, .47f); float d = smax(o, -in, .03f); d = smax(d, k.z - .24f - .04f * cosf(a * 2), .05f); d = smin(d, ell(sub(k, V(0, .47f, -.2f)), .13f, .2f, .3f), .15f);
          float r = hypotf(p.x, (p.z + .5f) * 1.5f), fold = .022f * sinf(atan2f(p.x, p.z + .5f) * 15 + p.y * 2) * ss(.9f, .3f, p.y); float body = r - mix(.95f, .3f, ss(-.1f, 1.0f, p.y)) + fold; body = mx(body, p.y - .74f); d = smin(d, body * .8f, .12f);
          V s = p; s.x = fabsf(s.x); float sl = cap(s, V(.55f, .52f, -.35f), V(.5f, .2f, .32f), .16f, .2f) + .012f * sinf(s.y * 40 + s.x * 20); sl = smax(sl, -sph(sub(s, V(.46f, .2f, .5f)), .16f), .03f); d = smin(d, sl * .8f, .12f); U(d * .85f, M_ROBE, .5f); }
        { V s = sub(p, V(0, .06f, .55f)); for (int i = 0; i < 5; i++) { V c = rz(sub(s, V(0, -.12f, .012f * i)), (i - 2) * .27f); U(box(sub(c, V(0, .36f, 0)), .13f, .185f, .004f, .004f), M_CARD, i); } }
        { V s = p; s.x = fabsf(s.x); if (len(sub(s, V(.3f, .2f, .6f))) - .4f < h.d) for (int i = 0; i < 4; i++) { V a = V(.4f, .12f + i * .055f, .5f), b = V(.29f, .17f + i * .062f, .66f), c = V(.19f - i * .012f, .155f + i * .062f, .665f); U(mn(cap(s, a, b, .021f, .02f), cap(s, b, c, .021f, .016f)), M_BONE, .8f); U(sph(sub(s, b), .027f), M_BONE, .8f); } }
        { V s = rz(sub(p, V(.92f, 1.2f, -.75f)), -.12f); U(cyl(s, .025f, 1.6f, .01f), M_WOOD, .3f); V b = sub(s, V(-.42f, .42f, 0)); float d = mx(hypotf(b.x, b.y) - .62f, -(hypotf(b.x + .08f, b.y + .16f) - .6f)); d = mx(d, -(b.y + .05f)); U(mx(d, fabsf(b.z) - .012f) * .9f, M_IRON, 1); }
        h = coins(h, p, -.62f, .75f, 5, .075f, 1); h = coins(h, p, -.45f, .92f, 2, .075f, 2); h = coins(h, p, .68f, .85f, 6, .075f, 3); h = coins(h, p, .5f, 1.0f, 1, .075f, 4); h = coins(h, p, .86f, .72f, 3, .075f, 5);
        break; }
    case S_ROOM: {
        U(box(sub(p, V(0, -.1f, .8f)), 2.6f, .1f, 2.0f, .03f), M_FELT, 0); U(box(sub(p, V(0, -.03f, -1.22f)), 2.8f, .09f, .12f, .05f), M_WOOD, 0);
        U(p.y + 1.6f, M_STONE, .5f);
        { H k = {1e9f, 0, 0}; k = wall(k, p, -4.2f, .8f, .42f); float w = hypotf(p.x, mx(p.y - .9f, 0)) - 1.05f, bx = fabsf(p.x) - 2.65f, n = mx(fabsf(bx) - .95f, hypotf(mx(fabsf(bx), 0) * .7f, mx(p.y - 1.5f, 0)) - .7f); U(mx(mx(k.d, -w), -n), M_STONE, k.id); U(mx(fabsf(w - .06f) - .1f, fabsf(p.z + 4.05f) - .16f), M_STONE, .9f); U(p.z + 5.6f - .1f * fbm(mul(p, 3)), M_STONE, .2f); }
        h = ossuary(h, p, -2.62f, -.55f, -4.35f, 5, 4, .23f); h = ossuary(h, p, 2.62f, -.55f, -4.35f, 5, 4, .23f);
        { V q = V(fabsf(p.x) - 1.42f, p.y, p.z + 3.85f); U(cyl(sub(q, V(0, 1, 0)), .19f, 3, .02f) + .012f * cosf(atan2f(q.z, q.x) * 8), M_STONE, .7f); U(box(sub(q, V(0, 1.55f, 0)), .28f, .1f, .28f, .04f), M_STONE, .8f); U(box(sub(q, V(0, -.35f, 0)), .3f, .14f, .3f, .04f), M_STONE, .6f); }
        h = coins(h, p, 1.62f, -.85f, 5, .08f, 1); h = coins(h, p, 1.4f, -.72f, 3, .08f, 2); h = coins(h, p, -1.05f, -.8f, 4, .08f, 5);
        break; }
    case S_FELT: case S_FELT2: {
        U(p.z - .008f * ns(mul(p, 60)) , M_FELT, S == S_FELT2);
        { V q = V(fabsf(p.x) - 2.0f, fabsf(p.y) - 1.5f, p.z); float d = mx(q.x, q.y); U(mx(-(d + .16f), 0) > 0 ? -(d + .14f) : hypotf(mx(-d - .0f, 0), p.z - .02f) - .16f, M_WOOD, 0); U(hypotf(d + .19f, p.z - .02f) - .022f, M_GOLD, .6f); }
        for (int i = 0; i < 4; i++) { V q = V(p.x - (i & 1 ? 1.79f : -1.79f), p.y - (i & 2 ? 1.29f : -1.29f), p.z); U(sph(V(q.x, q.y, q.z - .02f), .06f), M_GOLD, .9f); }
        break; }
    case S_COUNTER: case S_STONE: {
        if (S == S_COUNTER) { float b = fmodf(p.y + 10, .5f), e = mn(b, .5f - b); U((p.z - .03f * ss(0, .04f, e) - .012f * ns(V(p.x * 3, p.y * 40, 0))) * .8f, M_WOOD, floorf((p.y + 10) / .5f));
            float w = .015f * sinf(p.x * 9); U(box(sub(p, V(0, .62f + w, .05f)), 3, .52f, .02f, .02f), M_RUNNER, 0); for (int i = 0; i < 6; i++) { V q = V(p.x - 1.75f + i * .1f * (i & 1 ? 2.1f : 1), p.y + 1.15f - hsh(i, 2, 3) * .3f, p.z - .05f); V c = V(q.x, q.z, q.y); U(cyl(c, .085f, .014f, .008f), M_GOLD, hsh(i, 1, 1)); } }
        else { float id, e = bricks(p.x + 8.1f, p.y + 8.6f, 1.02f, .86f, &id), r = hypotf(p.x, p.y); float cr = fabsf(fbm(V(p.x * 1.4f, p.y * 1.4f, 2)) - .5f); float k = .06f * ss(0, .06f, e) + id * .03f + .05f * fbm(mul(p, 4)) - .035f * ss(.012f, 0, cr) * ss(.45f, .6f, ns(V(p.x * .9f, p.y * .9f, 5)));
            k -= .035f * (ss(.03f, .0f, fabsf(r - 1.25f)) + ss(.03f, .0f, fabsf(r - 1.05f)));
            float a = atan2f(p.y, p.x); if (r > 1.05f && r < 1.25f) k -= .03f * ss(.35f, .6f, sinf(a * 24)); { V s = V(p.x, p.y + .05f, 0); float f = .42f; V q = V(s.x / f, s.y / f, .45f); if (r < 1) k -= .05f * emblem(q.x, q.y + .1f); } U((p.z - k) * .7f, M_STONE, id); }
        break; }
    case S_SHOP: {
        U(p.y + 1.0f, M_WOOD, 1); { float b = fmodf(p.x + 20, .5f), e = mn(b, .5f - b); U((p.z + 2.6f - .04f * ss(0, .03f, e)) * .8f, M_WOOD, floorf((p.x + 20) / .5f) + 9); }
        for (int j = 0; j < 4; j++) { float y = -.42f + j * .78f; U(box(sub(p, V(0, y - .05f, -2.2f)), 3.4f, .04f, .36f, .01f), M_WOOD, 30 + j); if (fabsf(p.y - y - .3f) > .7f) continue;
            float i = roundf(p.x / .36f); for (int a = -1; a <= 1; a++) { float c = i + a, k = hsh(c, j, 11), t = hsh(c, j, 12); V q = sub(p, V(c * .36f + (k - .5f) * .06f, y, -2.12f + (t - .5f) * .1f)); if (fabsf(c) > 8) continue;
                if (t < .2f) U(skull(mul(ry(sub(q, V(0, .15f, 0)), (k - .5f)), 1 / .16f), 0) * .16f * .8f, M_BONE, k);
                else if (t < .72f) { float R = .08f + k * .05f, hh = .13f + hsh(c, j, 3) * .1f; float d = smin(cyl(sub(q, V(0, hh, 0)), R, hh - .01f, .04f), cyl(sub(q, V(0, hh * 2 + .04f, 0)), R * .38f, .07f, .01f), .05f); U(d, M_GLASS, k); U(cyl(sub(q, V(0, hh * 2 + .12f, 0)), R * .42f, .03f, .01f), M_BARK, .5f); }
                else for (int b = 0; b < 3; b++) { float hh = .18f + hsh(c, j, 20 + b) * .07f; U(box(rz(sub(q, V(-.1f + b * .09f, hh, 0)), b == 2 ? -.12f : 0), .036f, hh, .13f, .012f), M_BOOK, hsh(c, j, 30 + b)); } } }
        for (int s = -1; s <= 1; s++) U(box(sub(p, V(s * 1.75f, 1, -2.1f)), .07f, 2.6f, .4f, .02f), M_WOOD, 50 + s);
        for (int s = 0; s < 2; s++) { V q = sub(p, V(s ? 1.05f : -.72f, s ? 1.32f : 1.45f, -.9f)); float r = hypotf(q.x, q.z), a = atan2f(q.z, q.x); if (len(q) - .5f > h.d) continue; U(cyl(sub(q, V(0, .2f, 0)), .13f - q.y * .2f, .05f, .01f) * .8f, M_IRON, 0); U(cyl(sub(q, V(0, -.19f, 0)), .13f, .03f, .01f), M_IRON, 0); U(mx(hypotf(r - .125f, sinf(a * 2) * .12f) - .012f, fabsf(q.y) - .2f) * .7f, M_IRON, 0); U(cap(q, V(0, .2f, 0), V(0, 1.8f, 0), .012f, .012f), M_IRON, 0); }
        break; }
    case S_GRAVE: {
        float g = p.y + .35f * ns(V(p.x * .5f, 0, p.z * .5f)) + .05f * fbm(V(p.x * 4, 0, p.z * 4)) - .0f; U(g * .7f, M_DIRT, 0);
        static const float T[][5] = {{-1.9f, -1.2f, .35f, .6f, .1f}, {-.75f, -2.6f, .3f, .55f, -.1f}, {.35f, -1.7f, .33f, .65f, .06f}, {1.75f, -2.5f, .34f, .7f, -.12f}, {2.7f, -1.2f, .4f, .75f, .1f}, {-3.0f, -3.4f, .4f, .8f, .08f}, {.9f, -4.8f, .4f, .7f, .05f}, {-1.4f, -5.4f, .4f, .8f, -.05f}, {3.4f, -5, .4f, .9f, .1f}};
        for (int i = 0; i < 9; i++) { V q = sub(p, V(T[i][0], -.3f, T[i][1])); if (len(q) - 1.4f > h.d) continue; q = rz(ry(q, T[i][4] * 3), T[i][4]); float w = T[i][2], hh = T[i][3], d;
            if (i % 3 == 1) d = mn(box(sub(q, V(0, hh, 0)), .09f, hh, .07f, .02f), box(sub(q, V(0, hh * 1.35f, 0)), w, .09f, .07f, .02f)); else { d = mx(q.y - hh, fabsf(q.x) - w); d = mn(d, hypotf(q.x, q.y - hh) - w); d = mx(d, fabsf(q.z) - .09f) - .01f; if (d < .1f) { d -= .02f * fbm(mul(q, 6)); float r = skull(mul(V(q.x, q.y - hh, 0), 1 / (w * .5f)), 1); if (q.z > 0) d += .02f * ss(.05f, -.05f, r); } } U(d * .8f, M_STONE, .5f + i * .05f); }
        { V q = sub(p, V(-2.75f, -.2f, -4.2f)); static const float B[][8] = {{0, 0, 0, .1f, 1.3f, 0, .2f, .13f}, {.1f, 1.3f, 0, -.35f, 2.2f, .1f, .13f, .07f}, {.1f, 1.3f, 0, .75f, 2.1f, 0, .12f, .07f}, {-.35f, 2.2f, .1f, -1.0f, 2.6f, .2f, .07f, .02f}, {-.35f, 2.2f, .1f, -.1f, 3.1f, 0, .06f, .02f}, {.75f, 2.1f, 0, 1.6f, 2.35f, .1f, .07f, .02f}, {.75f, 2.1f, 0, .8f, 3.0f, 0, .06f, .02f}, {1.2f, 2.23f, .05f, 1.5f, 2.9f, 0, .04f, .012f}, {-.65f, 2.4f, .15f, -.8f, 3.1f, 0, .04f, .012f}, {.05f, .9f, 0, -.7f, 1.5f, .1f, .07f, .015f}, {1.6f, 2.35f, .1f, 2.2f, 2.1f, 0, .025f, .01f}};
          if (len(sub(q, V(.4f, 1.6f, 0))) - 2.6f < h.d) { float d = 9; for (int i = 0; i < 11; i++) d = smin(d, cap(q, V(B[i][0], B[i][1], B[i][2]), V(B[i][3], B[i][4], B[i][5]), B[i][6], B[i][7]), .05f); U((d - .02f * ns(V(q.x * 9, q.y * 3, q.z * 9))) * .8f, M_BARK, 0); } }
        break; }
    }
    return h;
}
static V eyes[2]; static const float HEADS[][4] = {{0, -.10f, 0, 0}, {0, -.12f, 0, .45f}, {.52f, -.02f, .05f, 0}, {-.52f, -.02f, -.05f, 0}, {0, .30f, 0, 0}, {.06f, -.20f, .07f, 1}, {-.34f, -.18f, .28f, .6f}}; // yaw, pitch, roll, jaw: rest, talk, left, right, down, laugh, hurt
static void table_lights(void)
{
    cam = V(0, 1.5f, 4.4f); look = V(0, .45f, 0); fov = .292f; offx = 36; offy = 16;
    candle(-1.02f, 0, .42f, .44f, .07f, 0, .8f); candle(-1.15f, 0, .66f, .24f, .075f, 0, .6f); candle(1.03f, 0, .44f, .36f, .075f, 1, .75f); candle(1.14f, 0, .70f, .22f, .075f, 1, .6f);
    Li[Ln++] = (L){V(.35f, 2.3f, -2.0f), .3f, mul(V(.40f, .66f, 1), 6.5f), 2, 0}; Li[Ln++] = (L){V(-1.5f, 1.5f, -1.7f), .3f, mul(V(.40f, .66f, 1), 2.2f), 2, 0}; Li[Ln++] = (L){V(0, 2.2f, 3.6f), .5f, mul(V(.55f, .62f, 1), .55f), 2, 0};
}
static void setup(void)
{
    haze = 0; hazec = V(0, 0, 0); offx = offy = 0;
    switch (S) {
    case S_KING: case S_QUEEN: case S_JACK: case S_SKULL: cam = V(0, .1f, 9); look = V(0, .1f, 0); fov = .2f; Li[Ln++] = (L){V(-5, 6, 7), 1.4f, mul(V(1, 1, 1), 60), 0, 0}; Li[Ln++] = (L){V(6, 0, 3), 1, mul(V(1, 1, 1), 10), 1, 0}; break;
    case S_DEN: who = F_DEATH; hpitch = -.1f; table_lights(); haze = .045f; hazec = V(.045f, .10f, .13f); candle(-1.9f, .1f, -2.85f, .2f, .06f, 0, .45f); candle(1.9f, .2f, -2.85f, .2f, .06f, 1, .45f); Li[Ln++] = (L){V(0, .7f, -4.1f), .25f, mul(V(.3f, .8f, .7f), 1.5f), 2, 0}; break;
    case S_FOE: { table_lights(); const float *a = HEADS[layer == 4 ? armpose : 0]; hyaw = a[0]; hpitch = a[1]; hroll = a[2]; jaw = a[3]; if (layer != 8) armpose = 0; if (who == F_GHOUL || who == F_HUNGRY) hpitch += .04f;
        for (int i = 0; i < 2; i++) { V e = V(FT[who].ex * (i ? 1 : -1), FT[who].ey, FT[who].ez + FT[who].er * .6f); eyes[i] = fromhead(e); e.z += .10f; if (FT[who].glowp > 0 && (i || FT[who].ex)) Li[Ln++] = (L){fromhead(e), .012f, mul(FT[who].glow, .012f * FT[who].glowp), 3, 1}; }
        if (who == F_TOLL) Li[Ln++] = (L){V(.67f, .96f, -.54f), .02f, mul(V(1, .6f, .2f), .10f), 3, 1}; break; }
    case S_TITLE: cam = V(0, 1.12f, 4.6f); look = V(0, .93f, 0); fov = .243f; offy = -2; haze = .035f; hazec = V(.10f, .16f, .30f);
        candle(-1.12f, 0, .3f, .52f, .075f, 0, 1.0f); candle(-.9f, 0, .52f, .3f, .08f, 0, .8f); candle(-1.28f, 0, .62f, .2f, .085f, 0, .55f); candle(1.1f, 0, .35f, .42f, .08f, 1, 1.0f); candle(1.27f, 0, .6f, .26f, .08f, 1, .7f);
        Li[Ln++] = (L){V(1.2f, 3.4f, -3.4f), .3f, mul(V(.42f, .62f, 1), 9), 2, 0}; Li[Ln++] = (L){V(0, 1.4f, 3.5f), .5f, mul(V(.5f, .6f, 1), .5f), 2, 0}; break;
    case S_ROOM: cam = V(0, 1.12f, 3.1f); look = V(0, .47f, -1.2f); fov = .345f; offx = 36; haze = .05f; hazec = V(.05f, .11f, .13f);
        candle(-1.02f, .0f, -.86f, .46f, .085f, 0, 1.0f); candle(-1.24f, .0f, -.66f, .28f, .09f, 0, .7f); candle(1.02f, 0, -.95f, .32f, .085f, 1, .9f); candle(1.22f, 0, -.72f, .5f, .085f, 1, 1.0f);
        candle(-1.95f, -.02f, -3.85f, .2f, .06f, 0, .7f); candle(1.95f, .1f, -3.85f, .2f, .06f, 1, .7f);
        Li[Ln++] = (L){V(0, .6f, -5.1f), .25f, mul(V(.3f, .8f, .7f), 1.3f), 2, 0}; Li[Ln++] = (L){V(0, 3.2f, 1.5f), .6f, mul(V(.5f, .7f, 1), 1.2f), 2, 0}; break;
    case S_FELT: case S_FELT2: cam = V(0, 0, 9); look = V(0, 0, 0); fov = .1645f; Li[Ln++] = (L){V(-1.5f, 1.7f, 1.3f), .1f, mul(V(1, .58f, .25f), 5.5f), 0, 0}; Li[Ln++] = (L){V(1.6f, 1.5f, 1.2f), .1f, mul(V(1, .58f, .25f), 4.5f), 1, 0}; Li[Ln++] = (L){V(0, -1.2f, 4), .5f, mul(V(.6f, .75f, 1), 6), 2, 0}; break;
    case S_COUNTER: cam = V(0, 0, 9); look = V(0, 0, 0); fov = .1645f; Li[Ln++] = (L){V(-1.6f, 1.8f, 1.1f), .1f, mul(V(1, .58f, .25f), 5), 0, 0}; Li[Ln++] = (L){V(1.8f, .9f, 1.2f), .1f, mul(V(1, .58f, .25f), 4.5f), 1, 0}; Li[Ln++] = (L){V(0, -1.2f, 4), .5f, mul(V(.8f, .7f, 1), 5), 2, 0}; break;
    case S_STONE: cam = V(0, 0, 9); look = V(0, 0, 0); fov = .1645f; Li[Ln++] = (L){V(-2.2f, 1.9f, .9f), .1f, mul(V(1, .58f, .25f), 4), 0, 0}; Li[Ln++] = (L){V(2.3f, -1.7f, .9f), .1f, mul(V(1, .5f, .25f), 3), 1, 0}; Li[Ln++] = (L){V(1.5f, 2.2f, 2.2f), .2f, mul(V(.45f, .6f, 1), 9), 2, 0}; break;
    case S_SHOP: cam = V(0, .75f, 3.2f); look = V(0, .72f, -2.2f); fov = .3f; offx = 36; haze = .02f; hazec = V(.14f, .07f, .03f);
        Li[Ln++] = (L){V(-.72f, 1.42f, -.9f), .06f, mul(V(1, .55f, .2f), 2.6f), 0, 1}; Li[Ln++] = (L){V(1.05f, 1.29f, -.9f), .06f, mul(V(1, .55f, .2f), 2.6f), 1, 1}; Li[Ln++] = (L){V(0, 1, 2.5f), .5f, mul(V(.6f, .45f, 1), 1.3f), 2, 0}; break;
    case S_GRAVE: cam = V(0, .75f, 3.6f); look = V(0, 1.15f, -3); fov = .42f; haze = .075f; hazec = V(.13f, .2f, .33f); Li[Ln++] = (L){V(3.2f, 6.5f, -11), .6f, mul(V(.55f, .72f, 1), 130), 2, 0}; Li[Ln++] = (L){V(-3, 5, 5), .8f, mul(V(.4f, .5f, 1), 7), 2, 0};
        candle(.02f, -.2f, -1.35f, .16f, .05f, 0, .8f); candle(.72f, -.2f, -1.5f, .12f, .05f, 1, .7f); candle(-1.5f, -.2f, -.85f, .14f, .05f, 0, .8f); break;
    }
}
static V albedo(const H *h, V p, V *n, float *gloss)
{
    *gloss = 0; float f; if (S >= S_DEN) p = h->q;
    if (h->m > X_FIRST) { int k = h->m - X_FIRST; V q = mul(p, MT[k].freq); if (h->m != X_LINEN && (p.y < -2 || p.y > 2)) q = mul(q, 1); if (vis != 15) q = q; *gloss = MT[k].gloss; f = fbm(q);
        switch (MT[k].pat) { case P_HAIR: f = .25f * f + .75f * ns(V(q.x * 1.6f, q.y * .25f, q.z * 1.6f)); break; case P_CLOTH: f = .5f * f + .5f * ns(mul(q, 4)); break; case P_SKIN: f = f * .75f + .25f * ns(mul(q, 3.5f)); { float sp = ns(mul(q, 2.3f)); if (sp > .8f) f -= .35f; } break; case P_BANDAGE: f = f * .6f + .4f * hsh((int)h->id + 50, 3, 3); break;
            case P_MARBLE: { float v = fabsf(fbm(mul(p, 1.6f + MT[k].freq * .3f)) - .5f); f = f * .5f + .5f; if (v < .012f && h->m == X_MARBLE) f = -.6f; } break; case P_LAVA: break; }
        return vmix(MT[k].a, MT[k].b, cl(f * 1.3f - .1f + h->id * .1f, -.6f, 1)); }
    switch (h->m) {
    case M_STONE: f = fbm(mul(p, 3)); { V c = vmix(V(.30f, .29f, .30f), V(.46f, .44f, .42f), f * .8f + h->id * .4f); float moss = ss(.52f, .7f, ns(mul(p, 1.7f)) * .6f + ns(mul(p, 9)) * .4f); return vmix(c, V(.17f, .24f, .13f), moss * .55f); }
    case M_WOOD: { V q = S == S_SHOP && (h->id > 8 && h->id < 29) ? V(p.y, p.x, p.z) : S == S_FELT || S == S_FELT2 ? (fabsf(p.x) / 2.0f > fabsf(p.y) / 1.5f ? V(p.y, p.x, p.z) : p) : S == S_COUNTER ? p : V(p.x, p.z + p.y, 0); float k = hsh(h->id, 4, 4); f = fbm(V(q.x * 1.5f + k * 9, q.y * 22, k * 5)); f = .55f * f + .45f * (.5f + .5f * sinf((q.y * 14 + ns(V(q.x * 1.2f, q.y * 3, k * 7)) * 5) * 2)); *gloss = .06f; return mul(vmix(V(.13f, .055f, .025f), V(.42f, .21f, .09f), f), .75f + k * .45f); }
    case M_FELT: { V c = S == S_FELT2 ? V(.36f, .045f, .05f) : S == S_TITLE || S >= S_DEN ? V(.05f, .22f, .16f) : V(.045f, .25f, .17f); f = ns(mul(p, 70)) * .35f + ns(mul(p, 6)) * .35f + .65f;
        if (S == S_FELT || S == S_FELT2) { float r = hypotf(p.x, p.y), g = ss(.012f, 0, fabsf(r - 1.02f)) + ss(.007f, 0, fabsf(r - .96f)); float a = atan2f(p.y, p.x); g += ss(.0f, .02f, .035f * sinf(a * 32) - fabsf(r - 1.1f)) * .8f; g += ss(.012f, 0, fabsf(fabsf(p.x) + fabsf(p.y) * 1.2f - 2.35f)); V q = V(p.x / .47f, (p.y - .14f) / .47f, .45f); if (r < .95f) g += emblem(q.x, q.y);
            float st = .75f + .25f * sinf((p.x + p.y) * 160); return vmix(mul(c, f), S == S_FELT2 ? V(.62f, .3f, .10f) : V(.42f, .40f, .16f), cl(g, 0, 1) * .55f * st); } return mul(c, f); }
    case M_RUNNER: { float a = fabsf(p.y - .62f); f = ns(mul(p, 60)) * .3f + .8f; float g = ss(.015f, 0, fabsf(a - .43f)) + ss(.0f, .02f, .05f - fabsf(fmodf(p.x + 20, .22f) - .11f) - fabsf(a - .34f)); g += ss(0, .02f, .1f - fabsf(fmodf(p.x + 20, .8f) - .4f) - a); return vmix(mul(V(.30f, .05f, .13f), f), V(.6f, .42f, .13f), cl(g, 0, 1) * .8f); }
    case M_BONE: f = fbm(mul(p, 7)); *gloss = .03f; return vmix(V(.72f, .64f, .47f), V(.86f, .81f, .67f), f * .6f + h->id * .4f);
    case M_GOLD: *gloss = .45f; return vmix(V(.95f, .62f, .18f), V(1, .75f, .33f), h->id);
    case M_WAX: return V(.88f, .78f, .58f); case M_WICK: return V(.02f, .02f, .02f);
    case M_CARD: { V s = rz(sub(p, V(0, -.06f, 0)), (h->id - 2) * .27f); s.y -= .36f; float e = mn(.13f - fabsf(s.x), .185f - fabsf(s.y)), g = fabsf(fmodf(s.x + s.y + 3, .05f) - .025f) + fabsf(fmodf(s.x - s.y + 3, .05f) - .025f); return e < .016f ? V(.85f, .78f, .62f) : e < .024f || g < .015f ? V(.8f, .5f, .15f) : V(.42f, .03f, .05f); }
    case M_CARD2: { float e = mn(.13f - fabsf(p.x), .185f - fabsf(p.y)), g = fabsf(fmodf(p.x + p.y + 3, .05f) - .025f) + fabsf(fmodf(p.x - p.y + 3, .05f) - .025f); return e < .016f ? V(.85f, .78f, .62f) : e < .024f || g < .015f ? V(.8f, .5f, .15f) : V(.42f, .03f, .05f); }
    case M_IRON: *gloss = .3f; return h->id > .5f ? V(.55f, .58f, .65f) : V(.12f, .12f, .14f);
    case M_GLASS: { *gloss = .25f; static const V C[] = {{.6f, .08f, .06f}, {.1f, .45f, .16f}, {.12f, .22f, .6f}, {.6f, .38f, .07f}, {.4f, .1f, .5f}, {.1f, .45f, .5f}}; return C[(int)(h->id * 5.99f)]; }
    case M_BOOK: { static const V C[] = {{.38f, .07f, .05f}, {.08f, .2f, .12f}, {.1f, .1f, .28f}, {.35f, .22f, .08f}, {.2f, .08f, .2f}}; float b = fmodf(p.y + 20, .13f); return b < .015f ? V(.7f, .5f, .2f) : C[(int)(h->id * 4.99f)]; }
    case M_DIRT: f = fbm(V(p.x * 5, 0, p.z * 5)); return vmix(V(.09f, .10f, .07f), V(.2f, .25f, .14f), f);
    case M_ROBE: f = ns(mul(p, 25)); if (S >= S_KING && S <= S_SKULL) return h->id > .75f ? V(.75f, .75f, .75f) : V(.3f, .3f, .3f); return mul(V(.10f, .075f, .15f), .8f + f * .4f);
    case M_BARK: return mul(V(.16f, .12f, .1f), .6f + ns(V(p.x * 20, p.y * 4, p.z * 20)) * .8f);
    } return V(.5f, .5f, .5f);
}
static V sky(V d) // night outside, a moon with a halo
{
    if (S == S_GRAVE || S == S_TITLE) { V m = S == S_GRAVE ? nor(V(3.0f, 3.35f, -11)) : nor(V(.62f, .82f, -7)); float c = dot(d, m), k = S == S_GRAVE ? .99665f : .9981f; float cloud = fbm(V(d.x * 6, d.y * 15, d.z * 3)); V s = vmix(V(.10f, .17f, .32f), V(.025f, .05f, .13f), ss(0, .5f, d.y)); s = add(s, mul(V(.2f, .3f, .5f), powf(mx(c, 0), S == S_GRAVE ? 60 : 90) * (.5f + cloud)));
        s = mul(s, .6f + cloud * .8f); if (c > k) { V q = mul(sub(d, m), 14); s = mul(V(.95f, .97f, .88f), .75f + .35f * fbm(mul(q, 2.5f))); } else if (hsh(d.x * 260, d.y * 260, 3) > .9965f && d.y > .1f) s = add(s, V(.4f, .45f, .5f)); return s; }
    return V(0, 0, 0);
}
static int march(V o, V d, float mxt, H *h, float *t) { float s = .002f; for (int i = 0; i < 220 && s < mxt; i++) { V p = add(o, mul(d, s)); *h = map(p); if (h->d < .0006f * (1 + s)) { *t = s; return 1; } s += mx(h->d, .0008f) * .92f; } *t = s; return 0; }
static V normal(V p) { float e = .0012f; H a = map(V(p.x + e, p.y - e, p.z - e)), b = map(V(p.x - e, p.y - e, p.z + e)), c = map(V(p.x - e, p.y + e, p.z - e)), d = map(V(p.x + e, p.y + e, p.z + e)); return nor(V(a.d - b.d - c.d + d.d, -a.d - b.d + c.d + d.d, -a.d + b.d - c.d + d.d)); }
static __thread uint32_t rs; static inline float rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return (rs & 0xFFFFFF) / 16777216.f; }
static V onsph(void) { float z = rnd() * 2 - 1, a = rnd() * 6.2831853f, r = sqrtf(1 - z * z); return V(r * cosf(a), r * sinf(a), z); }
static int trace(V o, V d, V out[4]) // returns whether the wanted layer was hit
{
    V th = V(1, 1, 1); H h; float t; int L1 = S == S_FOE ? 1 | layer : 1; if (S >= S_DEN) vis = L1;
    for (int b = 0; b < 4; b++) {
        int hit = march(o, d, 30, &h, &t); if (haze > 0 && b == 0) { float k = 1 - expf(-haze * t); out[2] = add(out[2], mul(hazec, k)); th = mul(th, 1 - k * .7f); }
        if (!hit) { if (b == 0 && S == S_FOE) return 0; out[2] = add(out[2], had(th, sky(d))); return 1; }
        if (b == 0 && S == S_FOE) { map(add(o, mul(d, t))); if (hit_layer == 1) return 0; if (layer != 2) { vis = 2; H k = map(add(o, mul(d, t))); if (k.d < -.003f) return 0; } } // inside the body: the body itself shows there
        if (h.m == M_GLOW) { out[3] = add(out[3], mul(had(th, FT[who].glow), 2.2f * (1 - h.id) * mix(.5f, 1, FT[who].glowp > 1 ? 1 : FT[who].glowp))); return 1; }
        if (h.m == M_EMIT) { out[2] = add(out[2], had(th, V(2.6f, .25f, .06f))); return 1; }
        V p = add(o, mul(d, t)), n = normal(p); float g; V a = albedo(&h, p, &n, &g); V q = add(p, mul(n, .004f)); vis = S == S_FOE && layer == 2 && b == 0 && rnd() < .5f ? 7 : 15; /* the arms move, so they only darken the chest a little */
        if (h.m == X_LAVA) { float cr = fabsf(fbm(mul(h.q, 1.9f)) - .47f), k = ss(.016f, .0f, cr); if (k > 0) out[3] = add(out[3], mul(had(th, FT[who].glow), k * 1.1f)); }
        if (g > 0 && rnd() < mx(g, g + (1 - g) * powf(1 - fabsf(dot(n, d)), 5) * .5f)) { // shiny: reflect, a little blurred; the lights themselves are visible in it
            V r = nor(add(sub(d, mul(n, 2 * dot(d, n))), mul(onsph(), .22f))); if (h.m == M_GOLD || h.m == M_IRON) th = had(th, a); for (int i = 0; i < Ln; i++) { V l = sub(Li[i].p, q); float D = len(l); l = mul(l, 1 / D); float s = powf(mx(dot(l, r), 0), 40); H hh; float tt; if (s > .02f && !march(q, l, D - Li[i].r * 1.3f - .02f, &hh, &tt)) out[Li[i].g] = add(out[Li[i].g], mul(had(th, Li[i].c), mn(s * 2.2f / (D * D), 4))); }
            o = q; d = r; continue; }
        th = had(th, a);
        for (int i = 0; i < Ln; i++) { V lp = add(Li[i].p, mul(onsph(), Li[i].r)), l = sub(lp, q); float D = len(l), c; l = mul(l, 1 / D); c = dot(n, l); if (h.m == M_WAX) c = c * .6f + .4f; if (c <= 0) continue; float e = c / (D * D + .02f); if (e * (Li[i].c.x + Li[i].c.z) < .0015f && rnd() < .8f) continue; H hh; float tt; float stop = Li[i].flame ? D - .11f : D - .01f; if (h.m == M_WAX && D < .3f) stop = 0;
            if (stop <= 0 || !march(q, l, stop, &hh, &tt)) out[Li[i].g] = add(out[Li[i].g], mul(had(th, Li[i].c), e)); }
        if (b >= 1) { float m = mx(th.x, mx(th.y, th.z)); if (rnd() > m) return 1; th = mul(th, 1 / m); }
        o = q; d = nor(add(n, mul(onsph(), .999f)));
    }
    return 1;
}
int main(int c, char **v)
{
    if (c < 4) return 1;
    if (!strncmp(v[1], "foe:", 4)) { // foe:NAME:LAYER:POSE
        char nm[32]; int l, ps; if (sscanf(v[1] + 4, "%31[^:]:%d:%d", nm, &l, &ps) != 3) return 1; for (who = 0; who < F_COUNT && strcmp(FNAME[who], nm); who++); if (who == F_COUNT) return 1;
        S = S_FOE; layer = l; armpose = ps; setup(); int spp = atoi(v[2]); float zk = getenv("ZK") ? atof(getenv("ZK")) : 1, zx = getenv("ZX") ? atof(getenv("ZX")) : 0, zy = getenv("ZY") ? atof(getenv("ZY")) : 0; /* ZK, ZX, ZY: a closer look */ static float im[152][176][13]; V f = nor(sub(look, cam)), r = nor(cross(f, V(0, 1, 0))), u = cross(r, f);
        #pragma omp parallel for schedule(dynamic, 1)
        for (int y = 0; y < 152; y++) for (int x = 0; x < 176; x++) { rs = (y * 7919 + x * 104729 + l * 31 + ps + 1) * 2654435761u | 1; for (int i = 0; i < 8; i++) rnd(); V s[4] = {{0}}; int got = 0;
            for (int i = 0; i < spp; i++) { if (i == 8 && !got && spp > 8) break; float a = ((x + rnd()) / zk + zx + 76 - 128 - offx) / 96 * fov, b = -((y + rnd()) / zk + zy + 8 - 96 - offy) / 96 * fov; V o[4] = {{0}}; if (!trace(cam, nor(add(f, add(mul(r, a), mul(u, b)))), o)) continue; got++; for (int k = 0; k < 4; k++) { float m = mx(o[k].x, mx(o[k].y, o[k].z)); if (m > 2.5f) o[k] = mul(o[k], 2.5f / m); s[k] = add(s[k], o[k]); } }
            for (int k = 0; k < 4 && got; k++) { im[y][x][k * 3] = s[k].x / got; im[y][x][k * 3 + 1] = s[k].y / got; im[y][x][k * 3 + 2] = s[k].z / got; } im[y][x][12] = (float)got / spp; }
        FILE *o = fopen(v[3], "wb"); fwrite(im, sizeof im, 1, o); fclose(o);
        for (int i = 0; i < 2; i++) { V q = sub(eyes[i], cam); float z = dot(q, f); printf("%d %d\n", (int)roundf(128 + offx + dot(q, r) / z / fov * 96), (int)roundf(96 + offy - dot(q, u) / z / fov * 96)); } return 0;
    }
    for (S = 0; S < S_FOE && strcmp(NAME[S], v[1]); S++); if (S == S_FOE) return 1;
    int spp = atoi(v[2]), W = 256, HH = 192; setup(); static float img[3][192][256][3];
    V f = nor(sub(look, cam)), r = nor(cross(f, V(0, 1, 0))), u = cross(r, f);
    #pragma omp parallel for schedule(dynamic, 1)
    for (int y = 0; y < HH; y++) for (int x = 0; x < W; x++) { rs = (y * 7919 + x * 104729 + 1) * 2654435761u | 1; for (int i = 0; i < 8; i++) rnd(); V s[3] = {{0}};
        for (int i = 0; i < spp; i++) { float a = (x + rnd() - 128 - offx) / 96 * fov, b = -(y + rnd() - 96 - offy) / 96 * fov; V o[4] = {{0}}; trace(cam, nor(add(f, add(mul(r, a), mul(u, b)))), o); for (int k = 0; k < 3; k++) { float m = mx(o[k].x, mx(o[k].y, o[k].z)); if (m > 2.5f) o[k] = mul(o[k], 2.5f / m); s[k] = add(s[k], o[k]); } }
        for (int k = 0; k < 3; k++) { img[k][y][x][0] = s[k].x / spp; img[k][y][x][1] = s[k].y / spp; img[k][y][x][2] = s[k].z / spp; } }
    FILE *o = fopen(v[3], "wb"); fwrite(img, sizeof img, 1, o); fclose(o);
    for (int i = 0; i < Ln; i++) if (Li[i].flame) { V q = sub(Li[i].p, cam); float z = dot(q, f); printf("%d %d %.2f\n", (int)roundf(128 + offx + dot(q, r) / z / fov * 96), (int)roundf(96 + offy - dot(q, u) / z / fov * 96), 1 / z / fov * 96); }
    return 0;
}
