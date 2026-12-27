// Movement and everything around the drawing: poses of the cards, particles, the opponent across the table, and the two layers behind.
// Included by game.c. Nothing in here changes the rules.
enum { PCY = 161, FOE_X = 164, FOE_Y = 107 };                                   // middle of the played cards; the opponent: the middle of the table, the chest
#include "talk.inc"
typedef struct { int x, y, ang, sc; } Pose;                                     // x, y in 1/8 px, sc: 256 = normal
static int16_t cva[MAXDECK], cs[MAXDECK];                                       // hand cards: speed of the angle, size (the angle ca and the turning over cflip are in game.c)
static Pose pcp[5];
static int foe_hit, foe_die, hp_view = 256, fire_pow, fire_left;
// The opponent acts: where the head turns and for how long, what the arms do, what is said. Counted in game steps
static struct { int head, head_t, arms, arms_t, seen, slam, lean, look_was; } act;
static struct { char s[48]; int n, t, voice; } speech; // n letters are there; t: how long it stays
static int foe_spr(void);
static void look(int head, int t) { act.head = head; act.head_t = t; }
static void arms(int pose, int t) { act.arms = pose; act.arms_t = t; }
static void speak(const char *s) { snprintf(speech.s, sizeof speech.s, "%s", s); speech.n = 0; speech.t = 110 + strlen(s) * 2; speech.voice = TALK[foe_spr()].voice; }
typedef struct { int x, y, vx, vy, g; int16_t t, t0; uint8_t shape, pal, top; } Part; static Part part[44]; static uint32_t prnd = 77;
static int rnd(int n) { prnd = prnd * 1664525u + 1013904223u; return (prnd >> 12) % n; }
static void spark(int top, int x, int y, int vx, int vy, int g, int t, int shape, int pal)
{
    int o = 0; for (int i = 0; i < 44; i++) { if (!part[i].t) { o = i; break; } if (part[i].t < part[o].t) o = i; }
    part[o] = (Part){x * 16, y * 16, vx, vy, g, t, t, shape, pal, top};
}
static void burst(int top, int x, int y, int n, int shape, int pal, int force) { for (int i = 0; i < n; i++) { int a = rnd(1024), v = force / 2 + rnd(force); spark(top, x, y, icos(a) * v >> 8, (isin(a) * v >> 8) - force / 3, 2, 18 + rnd(20), shape, pal); } }
static int wave(int speed, int k, int size) { return isin((aframe >> 2) * 4 * speed + k * 170) * size / 256; } // in steps of 4 frames, like view_key
static int hop(int p) { return p > 8 ? 12 - p : p / 2; }                        // 12 -> 0: quickly up, slowly down, at most 4

static int fan_ang(int i, int n) { int d = 2 * i - (n - 1), a = d * (n > 10 ? 16 : n > 7 ? 20 : 26) / 10; return a; }
static int fan_y(int i, int n) { int d = 2 * i - (n - 1), m = n > 1 ? n - 1 : 1; return d * d * (n > 5 ? 6 : 3) / (m * m); }

static double foe_total(void) { double s = 0; int h; if (duel()) { his_duel(&s, &h); return s; } return G.goal; }
static int foe_hp(void) { double g = foe_total(); if (g <= 0) return 256; double k = 1 - vscore / g; return k <= 0 ? 0 : k >= 1 ? 256 : (int)(k * 256) ? (int)(k * 256) : 1; }
static int foe_spr(void) { return G.blind == 0 ? SPR_B_SKEL : G.blind == 1 ? SPR_B_WIGHT : duel() ? FACES[him.face % NFACES] : G.boss; }

// The four candles on the table are the hands that are left; every hand played blows one out. Small left, small right, tall left, tall right
static const uint8_t SNUFF[4] = {1, 3, 0, 2}; static int candles = 4, candle_t;
static int candle_lit(int k) { for (int i = 0; i < 4; i++) if (SNUFF[i] == k) return i >= 4 - candles; return 1; }
static int foe_here(void) { return screen == SC_PLAY || screen == SC_OVER || (screen == SC_BLIND && (!VS.on || duel())); }
static void act_tick(void)
{
    if (act.head_t && !--act.head_t) act.head = HD_REST;
    if (act.arms_t && !--act.arms_t) act.arms = AR_CARDS;
    if (speech.t) { speech.t--; int l = strlen(speech.s); if (speech.n < l && frame % 2 == 0) { char c = speech.s[speech.n++]; if (c != ' ' && c != '.' && speech.n % 3 == 1) plat_sfx(SFX_VOICE, speech.voice + rnd(speech.voice / 5 + 1)); if (c == '.' || c == '!') speech.t += 4; } }
    int now = foe_here() ? foe_spr() + 1 + (screen << 8) : 0; if (act.seen != now) { // somebody new sits down, or it gets serious
        act.seen = now; speech.t = 0; act.head = HD_REST; act.head_t = 0; act.arms = AR_CARDS; act.arms_t = 0; act.slam = 0; act.lean = 0; if (screen == SC_PLAY) act.slam = 1; if (screen == SC_OVER) { act.slam = 1; } }
    if (!now) return;
    if (act.slam) {
        int t = act.slam++, big = G.blind == 2;
        if (screen == SC_PLAY) { if (t == 14) plat_sfx(SFX_LEAN, big ? 80 : 110); if (big && t == 34) { arms(AR_SLAM, 62); look(HD_LAUGH, 40); game_shake = 6; plat_sfx(SFX_SLAM, 100); for (int k = 0; k < 14; k++) spark(1, FOE_X - 70 + rnd(140), 146, rnd(17) - 8, -10 - rnd(18), 2, 20 + rnd(16), SP_DUST + rnd(2), 2); } if (t == (big ? 78 : 40)) { speak(TALK[foe_spr()].hello); act.slam = 0; } }
        else { if (t == 26) { arms(AR_SLAM, 9999); look(HD_LAUGH, 90); game_shake = 6; plat_sfx(SFX_SLAM, 85); } if (t == 60) { speak(TALK[foe_spr()].won); act.slam = 0; } }
    }
    if (screen != SC_PLAY || act.head_t || act.slam) return;
    if (phase == PH_IDLE && sel_mask != act.look_was) { if (sel_mask && rnd(3)) look(HD_DOWN, 34 + rnd(20)); }
    else if (rnd(170) == 0) { static const uint8_t H[] = {HD_LEFT, HD_RIGHT, HD_DOWN, HD_DOWN}; look(H[rnd(4)], 40 + rnd(50)); }
    else if (phase == PH_IDLE && rnd(900) == 0) arms(AR_RAISE, 60);
    act.look_was = sel_mask;
}

static void stage_tick(void) // once per game step
{
    since++;
    for (int i = 0; i < 44; i++) if (part[i].t) { Part *p = &part[i]; p->t--; p->x += p->vx; p->y += p->vy; p->vy += p->g; }
    { int want = screen == SC_PLAY && phase != PH_WON ? G.hands > 4 ? 4 : G.hands : screen == SC_OVER ? 1 : 4; if (want != candles && ++candle_t > (want < candles ? 10 : 4)) { // one after the other
        candle_t = 0; int k = SNUFF[want < candles ? 4 - candles : 3 - candles]; const int16_t *q = scene_flame[BG_DEN][k]; if (want < candles) { candles--; if (screen == SC_PLAY) { plat_sfx(SFX_SNUFF, 90 + rnd(20)); for (int i = 0; i < 9; i++) spark(1, q[0], q[1] - 2, rnd(9) - 4, -5 - rnd(9), 0, 26 + rnd(26), SP_DUST + rnd(2), 6); } } else { candles++; for (int i = 0; i < 4; i++) spark(1, q[0], q[1], rnd(17) - 8, -6 - rnd(9), 1, 12 + rnd(10), SP_DUST, 2); } } }
    act_tick();
    if (screen != SC_PLAY) { fire_pow = 0; hp_view = 256; foe_die = 0; foe_hit = 0; if (fire_left) { fire_left--; fire_step(0); } return; }
    for (int i = 0; i < G.hand_n; i++) { // a hand card leans into its movement and swings back
        int d = G.hand[i], sel = sel_mask >> i & 1, held = i == drag && tmoved, tx = held ? (tlast_x - CW / 2) * 8 : hand_x(i) * 8, lean = (tx - cx[d]) / 3; if (lean > 110) lean = 110; if (lean < -110) lean = -110;
        int want = ((held ? 0 : sel ? fan_ang(i, G.hand_n) / 2 : fan_ang(i, G.hand_n)) + lean) * 16; cva[d] += (want - ca[d]) / 7; cva[d] -= cva[d] / 4; ca[d] += cva[d]; if (cva[d] < 4 && cva[d] > -4 && want - ca[d] < 16 && ca[d] - want < 16) { ca[d] = want; cva[d] = 0; }
        int z = held ? 290 : sel ? 272 : 256; cs[d] += (z - cs[d]) / 3; if (z - cs[d] < 3 && cs[d] - z < 3) cs[d] = z; if (cflip[d]) cflip[d]--;
    }
    int hp = foe_hp(); if (hp_view > hp) { int s = (hp_view - hp) / 10; hp_view -= s > 1 ? s : 1; } else hp_view = hp;
    if (foe_hit) foe_hit--;
    if (foe_die && foe_die < 60) { foe_die++; if (foe_die < 44) spark(1, FOE_X - 44 + rnd(88), 150 - foe_die * 2 - rnd(12), rnd(16) - 8, -8 - rnd(14), -1, 24 + rnd(14), SP_DUST + rnd(2), 2); }
    for (int i = 0; i < pc_n; i++) {
        int x = FOE_X - pc_n * 17 + i * 34 + 17, tilt = (i * 37 + pc[i].rank * 5) % 11 - 5, t = phase == PH_FLY ? 26 - timer - i * 3 : 99, k = ease(t, 14), p = hop(card_pop[i]);
        pcp[i] = (Pose){(x + (128 - x) * k / 512) * 8, (PCY + 110 * k / 256 - p * 3) * 8, tilt + (i & 1 ? 150 : -150) * k / 256 + (card_pop[i] & 2 ? p * 5 : -p * 5), 256 + k / 2 + p * 14};
        if (phase == PH_FLY && t == 9) spark(1, x, PCY + 20, 0, -6, 0, 12, SP_DUST, 2);
    }
    int hot = phase >= PH_SCORE && phase <= PH_COUNT && foe_total() > 0 && vchips * vmult >= foe_total(); fire_pow += ((hot ? 256 : 0) - fire_pow) / 8; if (!hot && fire_pow < 12) fire_pow = 0;
    if (fire_pow) fire_left = 34; if (fire_left) { fire_left--; fire_step(fire_pow); if (fire_pow > 100 && frame % 4 == 0) spark(1, 8 + rnd(60), 104, rnd(9) - 4, -14 - rnd(12), -1, 26 + rnd(16), SP_DUST + rnd(2), 2); }
}

// ---------------------------------------------------------------- pictures that are put together once and kept
typedef struct { uint32_t key; uint16_t px[CW * CH]; } Pic; static Pic pics[26]; static int pic_next;
static uint16_t *pic_get(uint32_t key, int *made) { for (int i = 0; i < 26; i++) if (pics[i].key == key) { *made = 1; return pics[i].px; } Pic *p = &pics[pic_next]; pic_next = (pic_next + 1) % 26; p->key = key; *made = 0; return p->px; }
static uint16_t shade(uint16_t c, int k) { return blend(c, RGB(8, 3, 9), k); }
HOT static const uint16_t *card_pic(const Card *c, int cursed)
{
    static const uint16_t top[] = {0, RGB(22, 27, 31), RGB(31, 27, 15), RGB(27, 31, 31), RGB(24, 25, 28), RGB(31, 29, 17), 0, RGB(17, 16, 17), RGB(25, 31, 21)}, low[] = {0, RGB(14, 20, 30), RGB(31, 14, 7), RGB(18, 28, 31), RGB(15, 16, 20), RGB(29, 20, 5), 0, RGB(11, 10, 12), RGB(15, 27, 14)};
    static const uint16_t rainbow[] = {RGB(31, 21, 22), RGB(31, 27, 18), RGB(28, 31, 19), RGB(19, 31, 24), RGB(19, 27, 31), RGB(26, 21, 31)};
    if (face_down(c)) return art_backs + BACK[G.deck_id] * CW * CH;
    int shiny = c->enh == ENH_GLASS || c->enh == ENH_IRON || c->enh == ENH_GOLD || c->enh == ENH_LUCKY || c->enh == ENH_PRISM, ph = shiny ? (aframe >> 2) % 32 : 0, made; if (cursed) ph = 0;
    uint16_t *o = pic_get(0x10000000u | c->suit | c->rank << 2 | c->enh << 8 | cursed << 12 | ph << 16, &made); if (made) return o;
    const uint8_t *s = art_card_px + (c->suit * 13 + c->rank - 2) * CW * CH; uint16_t lut[64]; memcpy(lut, art_cards, 128); lut[0] = 0;
    for (int j = 0; j < CH; j++) {
        uint16_t *d = o + j * CW, pp = c->enh == ENH_PRISM ? rainbow[(j / 4 + ph / 2) % 6] : c->enh ? blend(top[c->enh], low[c->enh], j * 32 / CH) : art_cards[2]; const uint8_t *q = s + j * CW;
        if (cursed) pp = blend(RGB(15, 12, 18), RGB(8, 5, 11), j * 32 / CH);
        if (c->enh == ENH_STONE) { for (int i = 0; i < CW; i++) { int n = (i * 37 ^ j * 101 ^ (i / 3 * 13 + j / 4 * 29)) & 15, crack = i - 12 - (j % 9 < 5 ? j % 9 : 9 - j % 9) - j / 4; uint16_t r = i == 1 || j == 1 ? RGB(25, 24, 25) : i > CW - 3 || j > CH - 3 ? RGB(8, 7, 9) : crack == 0 ? RGB(7, 6, 8) : crack == 1 ? RGB(22, 21, 22) : n < 3 ? shade(pp, 8) : n < 5 ? blend(pp, WHITE, 5) : pp; d[i] = !q[i] ? 0 : q[i] == 1 ? lut[1] : r; } continue; }
        if (c->enh || cursed) { lut[2] = pp; lut[3] = shade(pp, 4); lut[4] = blend(pp, WHITE, cursed ? 4 : 20); }
        for (int i = 0; i < CW; i++) d[i] = lut[q[i]];
        if (cursed) for (int i = 0; i < CW; i++) if (q[i] > 4) d[i] = blend(d[i], RGB(9, 6, 11), 17);
        if (shiny && !cursed) for (int i = 0; i < CW; i++) { int w = i + j - ph * 5 + 40; if (q[i] > 1 && w >= 0 && w < 9) d[i] = blend(d[i], WHITE, w < 2 || w > 6 ? 9 : 18); }
    }
    if (cursed) for (int i = 0; i < 23; i++) for (int k = 0; k < 3; k++) { uint16_t r = k == 1 ? RGB(31, 9, 8) : RGB(19, 2, 4); int y = 7 + i * 31 / 22; o[y * CW + 5 + i + k] = r; o[y * CW + 28 - i - k + 1] = r; }
    return o;
}
static void card_at(FB f, int x, int y, const Card *c, int cursed, int ang, int sx, int sy) { g_spin(f, card_pic(c, cursed), CW, CH, x, y, ang, sx, sy); }
// a thing in a metal frame. rim: 0-3 rarity, 4 moon or spell, 5 pack, 6 relic; in: 0-4 edition, 5 sky, 6 pack, 7 relic
static const uint16_t *frame_pic(uint32_t what, const uint16_t *img, int rim, int in, int off)
{
    int made, ph = in > 0 && in < 5 && !off ? (aframe >> 2) % 32 : 0; uint16_t *o = pic_get(0x20000000u | what | off << 27 | ph << 20, &made); if (made) return o;
    memcpy(o, art_frames + (7 + in) * FW * FH, FW * FH * 2); g_blit(o, FW, FH, img, 32, 32, 1, 5);
    if (in > 0 && in < 5 && !off) for (int j = 4; j < FH - 4; j++) for (int i = 4; i < FW - 4; i++) { int w = i + j - ph * 5 + 40; if (w >= 0 && w < 8) o[j * FW + i] = blend(o[j * FW + i], WHITE, 11); else if (in == 4) { static const uint16_t R[] = {RGB(31, 6, 10), RGB(31, 26, 6), RGB(6, 31, 14), RGB(8, 16, 31)}; o[j * FW + i] = blend(o[j * FW + i], R[((i + j * 2) / 7 + ph / 2) & 3], 5); } }
    if (in == 3) for (int j = 4; j < FH - 4; j += 2) for (int i = 4; i < FW - 4; i++) o[j * FW + i] = blend(o[j * FW + i], RGB(20, 4, 31), 5);
    g_blit(o, FW, FH, art_frames + rim * FW * FH, FW, FH, 0, 0);
    if (off) for (int i = 0; i < FW * FH; i++) if (o[i]) { uint16_t q = o[i]; int g = ((q & 31) + (q >> 5 & 31) * 2 + (q >> 10 & 31)) >> 3; o[i] = RGB(g, g, g + 1); }
    return o;
}

static const uint16_t *halo_pic(void) // golden edge around a chosen card
{
    static uint16_t o[(CW + 6) * (CH + 6)]; if (!o[CW]) for (int y = 0; y < CH + 6; y++) for (int x = 0; x < CW + 6; x++) { int a = x < CW + 5 - x ? x : CW + 5 - x, b = y < CH + 5 - y ? y : CH + 5 - y, m = a < b ? a : b, k = a + b; if (k < 4 || m > 5) continue; o[y * (CW + 6) + x] = m == 0 || k == 4 ? RGB(16, 7, 2) : m == 1 ? RGB(31, 27, 14) : RGB(29, 18, 4); }
    return o;
}
static void foe_bar(FB f)
{
    int hp = foe_hp(), w = 150; if (foe_die) return; p_bar(f, FOE_X - w / 2, 184, w, 8, hp, hp_view - hp, G.blind == 2 ? RGB(29, 5, 8) : G.blind ? RGB(28, 14, 3) : RGB(8, 18, 29));
}

// ---------------------------------------------------------------- behind the drawing
static int scene_for(int scr)
{
    int boss = G.blind == 2;
    if (scr) return screen == SC_PLAY ? boss ? BG_FELT2 : BG_FELT : screen == SC_SHOP || screen == SC_CASH || screen == SC_PACK ? BG_COUNTER : BG_STONE;
    switch (screen) { case SC_PLAY: case SC_BLIND: case SC_CASH: case SC_OVER: return BG_DEN; case SC_SHOP: case SC_PACK: return BG_SHOP; case SC_WIN: return BG_DAWN; case SC_LOBBY: return BG_STONE; case SC_VSOVER: return vs.won == 1 ? BG_DAWN : BG_GRAVE; } // the room is black behind the score panel, so only for screens that have one
    return BG_TITLE;
}
static void put(Layer *l, int x, int y, int shape, int flags, int pal, int ang, int sx, int sy) { if (l->n < 64 && sx > 11 && sy > 11) l->s[l->n++] = (Spr){x, y, ang, sx, sy, shape, flags, pal}; }
static int flicker(int t, int k) { return (isin(t * 7 + k * 300) + isin(t * 17 + k * 77) / 2 + isin(t * 41 + k * 211) / 3) * 5 / 9; } // about -256..256, never quite the same
void game_layers(int scr, Layer *l)
{
    static struct { int bg, fade, light, was; } st[2] = {{-1, 0, 256, 0}, {-1, 0, 256, 0}}; static int anim; if (!scr) { anim++; enter++; enter_top++; }
    int want = scene_for(scr), i = scr; aframe = frame;
    if (st[i].bg != want) { st[i].fade = st[i].bg < 0 ? 0 : st[i].fade - 3; if (st[i].fade <= 0) { st[i].fade = 0; st[i].bg = want; } } else if (st[i].fade < 16) st[i].fade += 2;
    if (st[i].fade > 16) st[i].fade = 16;
    l->bg = st[i].bg; l->fog = l->bg == BG_TITLE || l->bg == BG_GRAVE || l->bg == BG_DAWN; l->fog_x = anim / 5; l->fog_y = 0; l->n = 0;
    int calm = scr ? (overlay ? 150 : l->bg == BG_STONE ? 190 : l->bg == BG_COUNTER ? 200 : 232) : 256; // darker behind text
    static uint16_t pals[2][256]; static struct { int light, red, sit, eyes, id, t, head, from, blend, hx, hy, blink, burnt; } fo = {.id = -1}; int fade = st[i].fade, den = !scr && l->bg == BG_DEN, here = den && foe_here();
    if (!scr) { // the opponent: comes out of the dark, breathes, follows the game
        int id = here ? foe_spr() : -1; if (id != fo.id) { fo.id = id; fo.light = 0; fo.eyes = 0; fo.sit = 0; fo.t = 0; fo.blend = 0; fo.head = fo.from = HD_REST; fo.hx = fo.hy = 0; } fo.t++;
        int want_l = !here ? 170 : screen == SC_BLIND ? 74 : screen == SC_OVER ? 210 : act.slam && since < 14 ? 60 : 256, red = den && G.blind == 2 && screen != SC_CASH ? 256 : 0; if (foe_hit > 8) want_l = 620; if (foe_die) want_l = 256 - foe_die * 2; if (screen == SC_PLAY && phase >= PH_SCORE && phase <= PH_COUNT && !foe_hit) want_l = 215;
        fo.light += (want_l - fo.light) / (foe_hit > 8 ? 3 : 10); fo.red += (red - fo.red) / 14 + (red > fo.red) - (red < fo.red); int up = fo.t > 24 ? 256 : 0; fo.eyes += (up - fo.eyes) / 8; if (up && fo.eyes < 250) fo.eyes++; int sit = screen == SC_PLAY && !(act.slam && since < 14) ? 256 : screen == SC_OVER ? 330 : 0; fo.sit += (sit - fo.sit) / 9;
        if (!fo.blink && rnd(210) == 0) fo.blink = 7; if (fo.blink) fo.blink--;
    }
    { static const int16_t N3[3] = {256, 256, 256}, RL[3] = {320, 150, 110}, RN[3] = {420, 40, 40}; int glow = den ? fo.light : 256, side = flicker(anim, 0), fa = flicker(anim, 3), fb = flicker(anim, 8);
      if (!scr) glow = glow * calm >> 8; else glow = st[i].light += (calm - st[i].light) / 6; Light li, fi; int red = den ? fo.red : 0;
      static int wl = 256, wr = 256; { static const int16_t W[3] = {36, 185, 256}; int a = den ? W[candle_lit(0) + candle_lit(1)] : 256, b = den ? W[candle_lit(2) + candle_lit(3)] : 256; if (den && candles == 1) b = 225; if (foe_hit > 8) a = b = 256; if (!scr) { wl += (a - wl) / 6; wr += (b - wr) / 6; } } int glow0 = glow; (void)glow0;
      int gl = glow * (256 + side * 70 / 256 + fa / 16) >> 8, gr = glow * (256 - side * 70 / 256 + fb / 16) >> 8, gn = den ? 110 + glow * 146 / 256 : glow; if (den) { gl = gl * wl >> 8; gr = gr * wr >> 8; } int beat = red ? isin(anim * 9) * red >> 13 : 0; gn += beat; if (gn > 330) gn = 330;
      for (int c = 0; c < 3; c++) { int rl = N3[c] + ((RL[c] - N3[c]) * red >> 8), rn = N3[c] + ((RN[c] - N3[c]) * red >> 8); li.g[0][c] = gl * rl >> 8; li.g[1][c] = gr * rl >> 8; li.g[2][c] = gn * rn >> (den ? 9 : 8); li.g[3][c] = 0; // the room
          int fl = 256 + ((rl - 256) * 2 / 5), fn = 256 + ((rn - 256) * 3 / 5); fi.g[0][c] = (gl * 3 / 2) * fl >> 8; fi.g[1][c] = (gr * (wl < 100 ? 7 : 4) / 6) * fl >> 8; fi.g[2][c] = (den && fo.light < 120 ? fo.light : gn * 11 / 8) * fn >> 8; fi.g[3][c] = fo.blink > 1 && fo.blink < 6 ? 0 : fo.eyes * (270 + isin(anim * 11) / 12) >> 8; } // the opponent
      for (int k = 0; k < 12; k++) { li.g[k / 3][k % 3] = li.g[k / 3][k % 3] * fade * fade >> 8; fi.g[k / 3][k % 3] = fi.g[k / 3][k % 3] * fade * fade >> 8; }
      static int pal_bg[2] = {-1, -1}; if ((anim & 1) == scr || pal_bg[scr] != l->bg) { pal_bg[scr] = l->bg; look_light(scr, l->bg, pals[scr], &li); } memcpy(l->pal, pals[scr], 480);
      l->foe = here; l->foe_new = 0;
      if (here) {
          static FoeShow was; static int was_t; FoeShow s = {fo.id}; int want = act.head_t ? act.head : HD_REST, talk = speech.t && speech.n < (int)strlen(speech.s); if (talk && (speech.n / 3) % 2 && want <= HD_TALK) want = HD_TALK; if (foe_hit > 4 || foe_die) want = HD_HURT;
          if (want != fo.head && !fo.blend) { fo.from = fo.head; fo.head = want; fo.blend = want == HD_TALK || fo.from == HD_TALK ? 2 : 5; } if (fo.blend) fo.blend--;
          static const int8_t HX[] = {0, 0, -3, 3, 0, 0, 5}, HY[] = {0, -1, 0, 0, 4, -4, 1}; int tx = HX[fo.head] * 16, ty = HY[fo.head] * 16 + isin(anim * 4) / 16; if (act.head_t && act.head == HD_LAUGH) ty += isin(anim * 90) / 9; fo.hx += (tx - fo.hx) / 4; fo.hy += (ty - fo.hy) / 4;
          s.head = fo.head; s.from = fo.from; s.blend = fo.blend > 0; s.hx = (fo.hx + 8) >> 4; s.hy = (fo.hy + 8) >> 4; s.arms = foe_hit > 12 ? AR_RAISE : act.arms_t ? act.arms : AR_CARDS; s.ay = s.arms == AR_SLAM ? 0 : (isin(anim * 4 + 200) + 256) / 260 + (s.arms == AR_CARDS && act.head_t && act.head == HD_DOWN ? -2 : 0); s.burn = foe_die; s.li = fi;
          int d = 0; for (int k = 0; k < 12; k++) { int q = s.li.g[k / 3][k % 3] - was.li.g[k / 3][k % 3]; d += q < 0 ? -q : q; } int moved = s.id != was.id || s.head != was.head || s.from != was.from || s.blend != was.blend || s.hx != was.hx || s.hy != was.hy || s.arms != was.arms || s.ay != was.ay || s.burn != was.burn;
          if (moved || (d > 60 && anim - was_t > 3) || d > 700 || fo.t == 1) { foe_compose(&s); was = s; was_t = anim; l->foe_new = 1; }
          int hit = foe_hit, br = isin(anim * 5), grow = 236 + fo.sit * 20 / 256; l->foe_x = FOE_X + (screen == SC_OVER ? 12 : 0) + (hit ? (hit & 2 ? 1 : -1) * hit / 6 : 0); l->foe_y = 146 + (256 - (fo.sit > 256 ? 256 : fo.sit)) * 5 / 256; l->foe_sx = grow - br / 100 + hit / 3; l->foe_sy = grow + br / 60 - hit / 2; l->foe_ang = isin(anim * 3) / 70 + (hit > 8 ? 9 : 0);
          if (act.arms_t > 52 && act.arms == AR_SLAM && screen == SC_PLAY) { l->foe_sy -= (act.arms_t - 52); l->foe_sx += (act.arms_t - 52) / 2; }
      }
    }
    { static const uint8_t FC[][3] = {{9, 13, 22}, {15, 19, 25}, {27, 15, 8}}; const uint8_t *c = FC[l->bg == BG_TITLE ? 0 : l->bg == BG_GRAVE ? 1 : 2]; for (int k = 0; k < 16; k++) { int q = k * st[i].fade; l->pal[240 + k] = RGB(c[0] * q / 240, c[1] * q / 240, c[2] * q / 240); } }
    // how the drawing slides in
    if (scr) { static int ov; if (st[1].was != overlay) { st[1].was = overlay; ov = 0; } int a = ease(ov, 9) * 26 / 256, b = ease(enter, 14) * (screen == SC_PLAY ? 24 : 90) / 256; ov++; l->slide_y = a > b ? a : b; l->slide_x = 0; }
    else { l->slide_x = ease(enter_top, 16) * 256 / 256; l->slide_y = 0; }
    // candle flames, dust in the light, shadows, sparks
    if (st[i].fade > 9) for (int k = 0; k < 8 && scene_flame[l->bg][k][2]; k++) { if (l->bg == BG_DEN && !candle_lit(k)) continue; const int16_t *q = scene_flame[l->bg][k]; int z = q[2] * 5 / 2 + flicker(anim * 2, k) / 14; put(l, q[0], q[1] + q[2] / 14 - 13 * z / 256, SP_FLAME + ((anim >> 2) + k * 2) % 6, 0, 1, flicker(anim, k + 5) / 24, z, z); }
    int nd = l->bg == BG_STONE || l->bg == BG_COUNTER ? 6 : 12; for (int k = 0; k < nd; k++) { int h = (k * 7919 + scr * 131) & 1023, v = 3 + k % 4, y = 200 - ((anim * v / 8 + h) % 216), x = (h * 5 + isin(anim * 2 + h) / 14 + k * 23) & 255; if ((anim + h) % 97 > 20) put(l, x, y, SP_DUST + (k % 5 == 0), 0, l->bg == BG_GRAVE ? 7 : 2, 0, 256, 256); }
    if (scr && screen == SC_PLAY && !overlay) {
        for (int k = 0; k < G.hand_n; k++) { int c = G.hand[k], up = cs[c] - 256; put(l, cx[c] / 8 + CW / 2 + 3 + up / 8, cy[c] / 8 + CH / 2 + 4 + up / 4, SP_CARDSHADE, SF_BLEND, 0, ca[c] / 16, cs[c], cs[c]); }
        for (int k = 0; k < 16; k++) if (fly[k].on && !fly[k].top) put(l, fly[k].x / 8 + CW / 2 + 7, fly[k].y / 8 + CH / 2 + 10, SP_CARDSHADE, SF_BLEND, 0, fly[k].ang, 256, 256);
    }
    if (scr && !overlay && (screen == SC_SHOP || screen == SC_PACK)) for (int k = 0; k < 6; k++) { if (screen == SC_SHOP ? !shop_item(k)->kind : k >= pack_n) continue; int up = k == pick ? 3 : 0; if (since > 14 + k * 4) put(l, (screen == SC_SHOP ? shop_x(k) : pack_x(k)) + 17 + 2 + up, (screen == SC_SHOP ? 5 : 26) + 21 + 4 + up, SP_CARDSHADE, SF_BLEND, 0, 0, 256, 236); }
    if (!scr && screen == SC_PLAY) {
        for (int k = 0; k < pc_n; k++) if (!(pc_break >> k & 1)) { int up = pcp[k].sc - 256; put(l, pcp[k].x / 8 + 3 + up / 8, pcp[k].y / 8 + 4 + up / 5, SP_CARDSHADE, SF_BLEND, 0, pcp[k].ang, pcp[k].sc, pcp[k].sc); }
    }
    if (!scr && (screen == SC_PLAY || screen == SC_BLIND || screen == SC_SHOP || screen == SC_CASH || screen == SC_PACK)) for (int k = 0; k < vtr_n; k++) put(l, tr_x(k, vtr_n, 78, 175) + 19, 5 + 21 + 4, SP_CARDSHADE, SF_BLEND, 0, 0, 256, 236);
    for (int k = 0; k < 44; k++) if (part[k].t && part[k].top == !scr) { Part *p = &part[k]; int s = p->shape == SP_TWINKLE ? SP_TWINKLE + (p->t0 - p->t) * 4 / p->t0 % 4 : p->shape, z = p->t < 8 ? 96 + p->t * 20 : 256; put(l, p->x / 16, p->y / 16, s, SF_FRONT, p->pal, p->shape >= SP_SPLINTER ? p->t * 40 : 0, z, z); }
}
