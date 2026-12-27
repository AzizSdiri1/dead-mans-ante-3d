// PC test harness. The bot and fuzzer go through the real touch/button input path.
//   host shots DIR | host bot|smart RUNS [seed] [stake] | host fuzz FRAMES [seed] | host rules
#include "../source/game.c"
#include <math.h>
#include <unistd.h>
#include <stdlib.h>
static uint16_t TOP[SCR_W * SCR_H], BOT[SCR_W * SCR_H];
static uint8_t disk[sizeof SV]; static int disk_ok, disk_n = sizeof SV;
static FILE *vid, *vid_log; static int vid_n; // the video: raw pictures of both screens, and which sound starts at which picture
static void heard(const char *k, int id, int p) { if (vid_log) fprintf(vid_log, "%s %d %d %d\n", k, vid_n, id, p); }
void plat_sfx(int id, int p) { if (id < 0 || id >= SFX_COUNT || p < 20 || p > 400) { fprintf(stderr, "bad sfx %d %d\n", id, p); abort(); } heard("s", id, p); }
void plat_music(int id, int p) { heard("m", id, p); }
void plat_save(const void *d, int n) { memcpy(disk, d, n); disk_ok = 1; }
int plat_load(void *d, int n) { if (!disk_ok) return 0; if (n > disk_n) n = disk_n; memcpy(d, disk, n); return n; }

static char files[2][200]; static int file_n[2]; static const char *bot_name = "Tester";
void plat_file_save(const char *p, const void *d, int n) { int k = p[1] != 'd' || p[2] != 's'; memcpy(files[k], d, n); file_n[k] = n; }
int plat_file_load(const char *p, void *d, int n) { int k = p[1] != 'd' || p[2] != 's'; if (n > file_n[k]) n = file_n[k]; memcpy(d, files[k], n); return n; }
void plat_name(char *o, int n) { snprintf(o, n, "%s", bot_name); }

static void die(const char *m) { fprintf(stderr, "INVARIANT: %s screen %d phase %d ov %d ante %d frame %d\n", m, screen, phase, overlay, G.ante, frame); abort(); }
static void check(void)
{
    if (G.hand_n < 0 || G.hand_n > MAXHAND || G.draw_n < 0) die("hand");
    if (G.tr_n < 0 || G.tr_n > MAXTR || G.cons_n < 0 || G.cons_n > MAXCONS) die("slots");
    if (G.deck_n > MAXDECK) die("deck");
    for (int i = 0; i < G.hand_n; i++) { if (G.hand[i] >= G.deck_n) die("hand idx"); for (int j = 0; j < i; j++) if (G.hand[i] == G.hand[j]) die("dup"); }
    for (int i = 0; i < G.hand_n; i++) if (!G.deck[G.hand[i]].rank) die("dead card in hand");
    if (sel_mask >> G.hand_n) die("selection");
    if (B_n > 56) die("buttons");
    if (!(G.score >= 0) || G.hands < 0 || G.discards < 0) die("numbers");
}
static int verify; // compare the skip-unchanged drawing against a full redraw after every step
static uint32_t stuck_at;
static void step(Input in, int r)
{
    if (stuck_at && net_ms() > stuck_at) { printf("STUCK screen %d phase %d ov %d room %d lap %d.%d ready %d fight %d score %.0f hands %d lives %d his %d | him: ver %d match %d/%d stage %d lap %d.%d ready %d fight %d last %d score %.0f %.0f hands %d %d away %d silent %d mask %d\n", screen, phase, overlay, room_state(), VS.lap, G.blind, me.ready, me.fight, me.score, me.hands, me.lives, vs.his_lives,
        him.ver, him.match, me.match, him.stage, him.lap, him.blind, him.ready, him.fight, him.last, him.score, him.last_score, him.hands, him.last_hands, away_ms(), room_silence(), room_mask()); abort(); }
    static uint16_t T2[SCR_W * SCR_H], B2[SCR_W * SCR_H];
    game_update(&in); check();
    if (verify) {
        game_render(TOP, BOT); touched = 2; game_render(T2, B2);
        if (memcmp(TOP, T2, sizeof T2)) { for (int i = 0; i < SCR_W * SCR_H; i++) if (TOP[i] != T2[i]) { fprintf(stderr, "at %d,%d since %d enter %d\n", i % 256, i / 256, since, enter_top); break; } die("top screen is stale"); }
        if (memcmp(BOT, B2, sizeof B2)) { for (int i = 0; i < SCR_W * SCR_H; i++) if (BOT[i] != B2[i]) { fprintf(stderr, "at %d,%d since %d\n", i % 256, i / 256, since); break; } die("bottom screen is stale"); }
    } else if (r) game_render(TOP, BOT);
}
static void film_step(void);
static void idle(int n) { while (n-- > 0) { step((Input){0}, 0); film_step(); } }
static void tap(int x, int y) { step((Input){0, 0, 1, x, y}, 0); step((Input){0, 0, 1, x, y}, 0); step((Input){0}, 0); }
static int click(int id) { build(); for (int i = 0; i < B_n; i++) if (B[i].id == id && B[i].en) { tap(B[i].x + B[i].w / 2, B[i].y + B[i].h / 2); return 1; } return 0; }
static int waited; // versus: time spent looking at the rival's score
static void wait_idle(void) { for (int i = 0; i < 6000 && screen == SC_PLAY && phase != PH_IDLE; i++) { step((Input){0, BTN_A, 0, 0, 0}, 0); if (phase == PH_WAIT) { usleep(1000); i = 0; waited++; if (vs_can_claim()) click(ID_CLAIM); } } if (screen == SC_PLAY && phase != PH_IDLE) die("stuck"); }

// What the DS shows: scene and fog, sprites, the drawing. The same order and the same sums as the hardware.
static void compose(int scr, uint16_t *o)
{
    static Layer l; static uint16_t under[SCR_W * SCR_H]; const uint16_t *front = scr ? BOT : TOP; game_layers(scr, &l); const uint8_t *z = look_scene(scr, l.bg), *px = z + BG_HEAD + 1536; const uint16_t *map = (const uint16_t *)(z + BG_HEAD);
    int used = z[0] | z[1] << 8; if (used > (l.fog ? 640 : 768)) { fprintf(stderr, "too many tiles\n"); abort(); }
    for (int y = 0; y < SCR_H; y++) for (int x = 0; x < SCR_W; x++) {
        uint16_t m = map[y / 8 * 32 + x / 8]; int t = (m & 1023) - BG_BLANK, q = px[t * 32 + (y & 7) * 4 + (x & 7) / 2] >> (x & 1) * 4 & 15; uint16_t c = q ? l.pal[(m >> 12) * 16 + q] : 0x8000;
        if (l.fog) { int fx = (x + l.fog_x) & 127, fy = (y + l.fog_y) & 63, w = fog_tiles[(fy / 8 * 16 + fx / 8) * 32 + (fy & 7) * 4 + (fx & 7) / 2] >> (fx & 1) * 4 & 15, r = 0; for (int k = 0; k < 15; k += 5) { int v = ((l.pal[240 + w] >> k & 31) * 6 + (c >> k & 31) * 15) >> 4; r |= (v > 31 ? 31 : v) << k; } c = r | 0x8000; }
        if (l.foe && !scr) { int s = isin(l.foe_ang), k = icos(l.foe_ang), a = k * 256 / l.foe_sx, b = s * 256 / l.foe_sx, e = -s * 256 / l.foe_sy, d = k * 256 / l.foe_sy, u = (FOE_PX << 8) + a * (x - l.foe_x) + b * (y - l.foe_y), v = (FOE_PY << 8) + e * (x - l.foe_x) + d * (y - l.foe_y); u >>= 8; v >>= 8; if ((unsigned)u < FOE_W && (unsigned)v < FOE_H && foe_px[v * FOE_W + u]) c = foe_px[v * FOE_W + u]; }
        under[y * SCR_W + x] = c;
    }
    for (int pass = 0; pass < 2; pass++) {
        if (pass) for (int y = 0; y < SCR_H; y++) for (int x = 0; x < SCR_W; x++) { int a = x - l.slide_x, b = y - l.slide_y; uint16_t c = a >= 0 && b >= 0 ? front[b * SCR_W + a] : 0; o[y * SCR_W + x] = c ? c : under[y * SCR_W + x]; }
        uint16_t *d = pass ? o : under; static uint8_t taken[SCR_W * SCR_H]; memset(taken, 0, sizeof taken);
        for (int i = 0; i < l.n; i++) { Spr *s = &l.s[i]; if (!!(s->flags & SF_FRONT) != pass) continue; int w = spr_table[s->shape].w, h = spr_table[s->shape].h, sn = isin(s->ang), cs2 = icos(s->ang), R = 64; const uint8_t *t = art_sprites + spr_table[s->shape].tile * 32;
            for (int y = -R; y < R; y++) for (int x = -R; x < R; x++) { int u = (x * cs2 + y * sn) / (int)s->sx + w / 2, v = (y * cs2 - x * sn) / (int)s->sy + h / 2, X = s->x + x, Y = s->y + y; if ((unsigned)u >= (unsigned)w || (unsigned)v >= (unsigned)h || (unsigned)X >= SCR_W || (unsigned)Y >= SCR_H) continue;
                int q = t[(v / 8 * (w / 8) + u / 8) * 32 + (v & 7) * 4 + (u & 7) / 2] >> (u & 1) * 4 & 15; if (!q) continue; uint16_t *e = &d[Y * SCR_W + X]; if (taken[Y * SCR_W + X]) continue; taken[Y * SCR_W + X] = 1; if (s->flags & SF_BLEND) { int r = 0; for (int k = 0; k < 15; k += 5) r |= ((*e >> k & 31) * 8 >> 4) << k; *e = r | 0x8000; } else *e = spr_pal[s->pal * 16 + q]; } }
    }
}
static void save_pic(const char *p)
{
    static uint16_t o[2][SCR_W * SCR_H]; compose(0, o[0]); compose(1, o[1]);
    FILE *f = fopen(p, "wb"); if (!f) { perror(p); exit(1); } fprintf(f, "P6\n256 392\n255\n");
    for (int y = 0; y < 392; y++) for (int x = 0; x < 256; x++) { uint16_t c = y < 192 ? o[0][y * 256 + x] : y >= 200 ? o[1][(y - 200) * 256 + x] : 0; uint8_t q[3] = {(c & 31) * 255 / 31, (c >> 5 & 31) * 255 / 31, (c >> 10 & 31) * 255 / 31}; fwrite(q, 1, 3, f); }
    fclose(f);
}
static void shot(const char *dir, const char *name)
{
    char p[512]; static Layer l; for (int i = 0; i < 60; i++) { game_layers(0, &l); game_layers(1, &l); } if (since < 60) since = 60; touched = 2; game_render(TOP, BOT);
    snprintf(p, 512, "%s/%s.ppm", dir, name); save_pic(p);
}
static int pen_x = 128, pen_y = 170, pen_down, pen_t; // the stylus in the video
static void vid_step(void)
{
    static uint16_t o[2 * SCR_W * SCR_H]; static uint8_t q[2 * SCR_W * SCR_H * 3]; game_render(TOP, BOT); compose(0, o); compose(1, o + SCR_W * SCR_H);
    for (int i = 0; i < 2 * SCR_W * SCR_H; i++) { uint16_t c = o[i]; for (int k = 0; k < 3; k++) q[i * 3 + k] = (c >> k * 5 & 31) * 255 / 31; }
    if (pen_t > 0) { pen_t--; for (int y = -7; y <= 7; y++) for (int x = -7; x <= 7; x++) { int d = x * x + y * y, X = pen_x + x, Y = pen_y + y, R = pen_down ? 20 : 42; if (d > R || (!pen_down && d < 22) || (unsigned)X >= SCR_W || (unsigned)Y >= SCR_H) continue; uint8_t *e = q + ((SCR_H + Y) * SCR_W + X) * 3; for (int k = 0; k < 3; k++) e[k] = (e[k] + 255 * 3) / 4; } }
    fwrite(q, 1, sizeof q, vid); vid_n++;
}
static const char *film; static int film_n, film_every = 2; // a picture of every second step, to look at the movement
static void film_step(void) { static int k; if (vid) { vid_step(); return; } if (!film || k++ % film_every) return; char p[512]; game_render(TOP, BOT); snprintf(p, 512, "%s/f%04d.ppm", film, film_n++); save_pic(p); }

static void sel_exact(int mask) { for (int i = 0; i < G.hand_n; i++) if ((mask ^ sel_mask) >> i & 1) tap(hand_x(i) + (i == G.hand_n - 1 ? 13 : 3), 122); }
static int best_mask(int *type, double *val)
{
    int bm = 0; *val = -1;
    for (int m = 1; m < 1 << G.hand_n; m++) {
        int n = __builtin_popcount(m); if (n > 5) continue;
        int s[5], k = 0; for (int i = 0; i < G.hand_n; i++) if (m >> i & 1) s[k++] = i;
        if (play_error(s, n)) continue;
        static Run keep; keep = G; rules_play(s, n); double v = ev_score + n * 0.01; int t = ev_type; G = keep; // score it for real, then take it back
        if (v > *val) { *val = v; bm = m; *type = t; }
    }
    return bm;
}
static void bot_round(void)
{
    while (screen == SC_PLAY) {
        wait_idle(); if (screen != SC_PLAY) break;
        for (int i = 0; i < G.cons_n; i++) if (G.cons[i] < NHANDS || !SPELL[G.cons[i] - NHANDS].maxsel) { int n = G.cons_n; tap(cons_x(i) + 5, 20); if (consel == i) click(ID_USE); if (overlay) click(ID_BACK); wait_idle(); if (G.cons_n < n) i--; }
            else if (SPELL[G.cons[i] - NHANDS].maxsel && G.hand_n > 2) { int n = G.cons_n; sel_exact(SPELL[G.cons[i] - NHANDS].maxsel >= 2 ? 3 : 1); tap(cons_x(i) + 5, 20); if (consel == i) click(ID_USE); if (overlay) click(ID_BACK); wait_idle(); if (G.cons_n < n) i--; }
        int t = 0; double v; int m = best_mask(&t, &v); if (!m) { if (G.discards > 0) { sel_exact(1); click(ID_DISC); continue; } m = 1; for (int i = 1; i < G.hand_n && i < 5; i++) m |= 1 << i; sel_exact(m); int h = G.hands; click(ID_PLAY); wait_idle(); if (screen == SC_PLAY && G.hands == h) { end_run(); go(SC_OVER); return; } continue; }
        if (t < H_STRAIGHT && G.discards > 0 && v * G.hands < (G.goal - G.score)) { // chase the most common suit
            int ct[4] = {0}, s = 0, d = 0, k = 0; for (int i = 0; i < G.hand_n; i++) ct[G.deck[G.hand[i]].suit]++; for (int i = 1; i < 4; i++) if (ct[i] > ct[s]) s = i;
            for (int i = G.hand_n - 1; i >= 0 && k < 5; i--) if (ct[s] >= 4 ? G.deck[G.hand[i]].suit != s : !(m >> i & 1)) { d |= 1 << i; k++; }
            if (d) { sel_exact(d); click(ID_DISC); continue; }
        }
        sel_exact(m); if (!click(ID_PLAY) && !(VS.on && phase != PH_IDLE)) die("cannot play");
    }
}
static int bot_stake, smart;
// how good the trinkets are: the average (log) best hand out of a few random deals
static double strength(void)
{
    static Run was; was = G; double sum = 0;
    for (int d = 0; d < 6; d++) {
        G = was; G.rng = 77 + d * 1234567; G.in_shop = 0; G.blind = 0; G.hands = 3; G.hand_n = 0; G.draw_n = G.deck_n; for (int i = 0; i < G.deck_n; i++) G.draw[i] = i;
        for (int i = G.deck_n - 1; i > 0; i--) { int j = rnd_n(i + 1); uint8_t t = G.draw[i]; G.draw[i] = G.draw[j]; G.draw[j] = t; }
        while (G.hand_n < hand_size() && G.hand_n < 10) G.hand[G.hand_n++] = G.draw[--G.draw_n];
        int t; double v; best_mask(&t, &v); sum += log(v + 1);
    }
    G = was; return sum / 6;
}
static void smart_shop(void)
{
    for (int i = 0; i < 3; i++) {
        Offer *o = shop_item(i); if (o->kind != OF_TRINKET || !can_pay(offer_cost(o))) continue;
        double base = strength(), best = base + .12; int slot = -2; static Run was; was = G;
        if (G.tr_n < max_trinkets()) { if (!gain(o)) { double v = strength(); if (v > best || (G.tr_n < 3 && v >= base)) { best = v; slot = -1; } } G = was; }
        else for (int k = 0; k < G.tr_n; k++) { sell_trinket(k); if (!gain(o)) { double v = strength(); if (v > best) { best = v; slot = k; } } G = was; }
        if (slot == -2) continue;
        if (slot >= 0) sell_trinket(slot);
        click(ID_ITEM + i); click(ID_BUY); if (overlay) click(ID_BACK);
    }
}
static int run_bot(uint32_t seed, int deck, int *ante, int *won)
{
    disk_ok = 0; game_init(seed); *won = 0; SV.st.speed = seed & 3;
    click(ID_NEW); deck_choice = 0; for (int i = 0; i < deck; i++) click(ID_NEXT);
    SV.st.stakes = 4; for (int i = 0; i < bot_stake; i++) click(ID_SNEXT);
    click(ID_START); if (G.stake != bot_stake || G.deck_id != deck) die("deck");
    if (screen != SC_BLIND) die("start");
    for (int guard = 0; guard < 400; guard++) {
        if (screen == SC_BLIND) { if (rand() % 25 == 0 && !smart && G.blind < 2) { click(ID_SKIP); continue; } click(ID_PLAYB); bot_round(); }
        else if (screen == SC_CASH) { idle(200); click(ID_COLLECT); }
        else if (screen == SC_SHOP) {
            for (int tries = 0; tries < 6 && screen == SC_SHOP; tries++) {
                if (smart) smart_shop();
                for (int i = 5; i >= 0 && screen == SC_SHOP; i--) if (shop_item(i)->kind && !(smart && (shop_item(i)->kind == OF_TRINKET || (i > 2 && G.money < 14))) && can_pay(offer_cost(shop_item(i))) && (i < 3 || i == 5 || G.tr_n >= 4)) { click(ID_ITEM + i); click(ID_BUY); if (overlay) click(ID_BACK);
                    if (screen == SC_PACK) { click(ID_ITEM + rand() % pack_n); if (!click(ID_TAKE)) die("take"); if (overlay) click(ID_BACK); if (screen == SC_PACK) click(ID_SKIP); } }
                if (screen == SC_SHOP && G.money > (smart ? 25 + reroll_cost() : 14) && (smart || G.tr_n < max_trinkets())) click(ID_REROLL); else break;
            }
            click(ID_LEAVE);
        } else if (screen == SC_WIN) { *won = 1; *ante = 8; return 1; }
        else if (screen == SC_OVER) { *ante = G.ante; return 1; }
        else die("lost");
    }
    die("run never ends"); return 0;
}
static int ex(const char *s, int prism) { Card c[5]; int n = 0, m; static const char *R = "??23456789TJQKA", *S = "shcd"; for (; *s; s += 2) c[n++] = (Card){strchr(R + 2, s[0]) - R, strchr(S, s[1]) - S}; if (prism) c[0].enh = ENH_PRISM; return eval_hand(c, n, &m) * 100 + m; }
#define EXPECT(e, v) do { int g_ = (e); if (g_ != (v)) { printf("FAIL %s = %d want %d\n", #e, g_, v); bad++; } } while (0)
static int test_rules(void)
{
    int bad = 0; run_new(5, 0, 0);
    EXPECT(ex("As", 0), 1); EXPECT(ex("2sKd5h", 0), 2); EXPECT(ex("AsAd5h", 0), 103); EXPECT(ex("AsAd5h5c9d", 0), 215); EXPECT(ex("AsAd5hAc9d", 0), 311);
    EXPECT(ex("As2d3h4c5d", 0), 431); EXPECT(ex("TsJdQhKcAd", 0), 431); EXPECT(ex("QsKdAh2c3d", 0), 4); EXPECT(ex("2s7s9sJsKs", 0), 531); EXPECT(ex("2d7s9sJsKs", 1), 531);
    EXPECT(ex("5s5d5h9c9d", 0), 631); EXPECT(ex("5s5d5h5c9d", 0), 715); EXPECT(ex("5s6s7s8s9s", 0), 831); EXPECT(ex("5s5d5h5c5d", 0), 931); EXPECT(ex("5s5s5s9s9s", 0), 1031); EXPECT(ex("5s5s5s5s5s", 0), 1131);
    G.tr[G.tr_n++] = (Trinket){SPR_T_DECK, 0, 0, 0, 0}; EXPECT(ex("5s6d7h8cKd", 0), 415); EXPECT(ex("5s9sJsKs2d", 0), 515);
    // score: pair of kings = (10+10+10)x2 = 60, +4 mult = 180, Phantom copies the Key = 300
    run_new(5, 0, 0); round_start(); int s[2] = {0, 1};
    #define DEAL G.hand_n = 2; G.hand[0] = 11; G.hand[1] = 24
    DEAL; rules_play(s, 2); EXPECT((int)ev_score, 60);
    G.tr[0] = (Trinket){SPR_T_KEY, 0, 0, 0, 0}; G.tr_n = 1; DEAL; rules_play(s, 2); EXPECT((int)ev_score, 180);
    G.tr[1] = G.tr[0]; G.tr[0].id = SPR_T_PHANTOM; G.tr_n = 2; DEAL; rules_play(s, 2); EXPECT((int)ev_score, 300);
    G.tr[1].id = SPR_T_MIRROR; G.tr_n = 2; G.hands = 4; DEAL; rules_play(s, 2); EXPECT((int)ev_score, 140); // K x5, K x1: (10+50+10)x2
    G.tr_n = 0; G.blind = 2; G.boss = SPR_B_VAMPIRE; DEAL; rules_play(s, 2); EXPECT((int)ev_score, 20);
    char b[32]; fmt_num(1234567, b); EXPECT(strcmp(b, "1,234,567"), 0); fmt_num(1.5e12, b); EXPECT(strcmp(b, "1.50e12"), 0);
    for (int i = 0; i < SPR_T_COUNT; i++) if (!TRINKET[i].name) bad++, printf("trinket %d missing\n", i);
    printf("rules: %s\n", bad ? "FAILED" : "ok"); return bad;
}
#include "trinkets.h"
static void shots(const char *d)
{
    game_init(77); idle(30); shot(d, "01_title"); click(ID_HELP); shot(d, "02_help"); click(ID_BACK);
    for (int i = 0; i < 90; i++) SV.st.seen[i >> 3] |= 1 << (i & 7);
    click(ID_FOUND); shot(d, "22_found"); for (int i = 0; i < 4; i++) click(ID_NEXT); click(ID_COL + 2); shot(d, "23_found2"); click(ID_COL + 20); shot(d, "24_found3"); click(ID_BACK); click(ID_NEW); click(ID_NEXT); shot(d, "03_deck"); click(ID_START);
    idle(40); shot(d, "04_blind"); click(ID_PLAYB); wait_idle(); idle(20);
    static const uint8_t T[] = {SPR_T_KEY, SPR_T_LANTERN, SPR_T_BOOK, SPR_T_SKULL, SPR_T_RING_PAIR}; static const uint8_t E[] = {0, 1, 0, 2, 3};
    for (int i = 0; i < 5; i++) G.tr[i] = (Trinket){T[i], E[i], 0, 0, T[i] == SPR_T_BOOK ? 175 : 0};
    { int a = G.hand[0], c = G.hand[3], y = 120; // drag the first card three places to the right
      for (int x = hand_x(0) + 5; x <= hand_x(3) + 8; x += 6) step((Input){0, 0, 1, x, y}, 0);
      step((Input){0}, 0); if (G.hand[3] != a || G.hand[2] != c || sel_mask) die("drag"); }
    G.tr_n = 5; G.cons[0] = 5; G.cons[1] = S_FIRE; G.cons_n = 2; for (int i = 0; i < 6; i++) G.deck[G.hand[i]].enh = i + 1;
    G.deck[G.hand[6]].enh = ENH_STONE; G.deck[G.hand[7]].enh = ENH_LUCKY; sync_view(); sel_exact(1 << 7); shot(d, "05a_card"); sel_exact(1 << 6); shot(d, "05b_stone");
    int t; double v; sel_exact(best_mask(&t, &v)); idle(30); shot(d, "05_play"); tap(57, 20); idle(5); shot(d, "06_spell"); tap(57, 20);
    click(ID_PLAY); idle(22); shot(d, "07_fly"); for (int i = 0; i < 300 && phase != PH_SCORE; i++) idle(1); idle(75); shot(d, "08_score"); for (int i = 0; i < 900 && phase != PH_COUNT; i++) idle(1); idle(20); shot(d, "09_count");
    G.score = G.goal; for (int i = 0; i < 900 && screen == SC_PLAY; i++) idle(1); idle(120); shot(d, "10_cash"); G.money = 40; click(ID_COLLECT); idle(60); shot(d, "11_shop"); click(ID_ITEM); shot(d, "12_shop_item");
    click(ID_ITEM + 3); click(ID_BUY); if (screen == SC_PACK) { click(ID_ITEM + 1); shot(d, "13_pack"); click(ID_SKIP); }
    click(ID_TRINK); click(ID_TR + 2); shot(d, "14_trinkets"); click(ID_BACK); click(ID_PILE); shot(d, "15_pile"); click(ID_HANDS); shot(d, "16_hands"); click(ID_BACK);
    G.blind = 2; G.boss = SPR_B_HELLION; click(ID_LEAVE); idle(30); shot(d, "17_boss"); click(ID_PLAYB); wait_idle(); idle(80); shot(d, "18_bossplay"); step((Input){BTN_START, 0, 0, 0, 0}, 0); shot(d, "19_pause"); click(ID_BACK);
    G.hands = 1; G.goal = 1e9; sel_exact(1); click(ID_PLAY); for (int i = 0; i < 900 && screen == SC_PLAY; i++) idle(1); idle(70); shot(d, "20_over"); opened_stake = 1; go(SC_WIN); idle(90); shot(d, "21_win");
    // crowded: 12 trinkets, 6 consumables, 16 cards, and the boss that hides faces
    game_init(5); click(ID_NEW); SV.st.stakes = 4; SV.st.deck_won[0] = 3; click(ID_SNEXT); click(ID_SNEXT); shot(d, "25_stake"); click(ID_START); G.tr_n = 12; for (int i = 0; i < 12; i++) G.tr[i] = (Trinket){SPR_T_CROWN - 5 + i, i % 5, 0, 0, trinket_start(SPR_T_CROWN - 5 + i)};
    for (int i = 0; i < 12; i++) if (G.tr[i].id >= SPR_T_COUNT || G.tr[i].id == SPR_T_SAINT) G.tr[i].id = SPR_T_KEY + i;
    G.tr[0].id = SPR_T_TURTLE; G.tr[0].val = 9; G.cons_n = 6; for (int i = 0; i < 6; i++) G.cons[i] = S_WHEEL - 1 + i; G.blind = 2; G.boss = 19; sync_view(); idle(30); shot(d, "26_blind");
    click(ID_PLAYB); wait_idle(); idle(30); sel_exact(1); shot(d, "27_crowded"); click(ID_CONS + 4); shot(d, "28_cons"); click(ID_TRINK); click(ID_TR + 4); shot(d, "29_many");
}
static int test_save(void)
{
    disk_ok = 0; game_init(9); click(ID_NEW); click(ID_START); click(ID_PLAYB); wait_idle(); G.score = G.goal; int t; double v; sel_exact(best_mask(&t, &v)); click(ID_PLAY);
    for (int i = 0; i < 900 && screen != SC_CASH; i++) idle(1);
    idle(200); click(ID_COLLECT); if (screen != SC_SHOP) die("shop");
    Run was = G; int bad = 0; game_init(10); EXPECT(has_run, 1); click(ID_CONT); EXPECT(screen, SC_SHOP); EXPECT(memcmp(&was, &G, sizeof G), 0);
    click(ID_LEAVE); game_init(11); click(ID_CONT); EXPECT(screen, SC_BLIND); EXPECT(G.blind, 1);
    { // saves from the first two versions: the statistics move over, the run cannot
        struct { uint32_t magic; int wins, best_ante, runs; double best; int speed, x; } old = {0x444D4133u, 2, 8, 31, 5e6, 2, 0};
        static uint8_t was_disk[sizeof SV]; memcpy(was_disk, disk, sizeof disk); memset(disk, 0x11, sizeof disk); memcpy(disk + 888, &old, sizeof old);
        disk_n = 888 + 32; game_init(13); EXPECT(has_run, 0); EXPECT(SV.st.wins, 2); EXPECT(SV.st.runs, 31); EXPECT(SV.st.best == 5e6, 1); EXPECT(SV.st.speed, 2); EXPECT(SV.st.stakes, 1);
        disk_n = 888 + 24; game_init(13); EXPECT(SV.st.wins, 2); EXPECT(SV.st.speed, 0); memcpy(disk, was_disk, sizeof disk); disk_n = sizeof SV; }
    disk_n = 100; game_init(14); EXPECT(has_run, 0); disk_n = sizeof SV; // cut short
    disk[offsetof(__typeof__(SV), run) + 40] ^= 1; game_init(12); EXPECT(has_run, 0); // a damaged save is refused
    printf("save: %s\n", bad ? "FAILED" : "ok"); return bad;
}
// trinkets can be sold from every screen, and running out of room leads straight to selling
static int test_sell(void)
{
    int bad = 0; disk_ok = 0; game_init(21); click(ID_NEW); click(ID_START);
    #define FILL(n) G.tr_n = n; for (int i = 0; i < n; i++) G.tr[i] = (Trinket){SPR_T_KEY + i}; sync_view()
    FILL(5); EXPECT(click(ID_TRINK), 1); click(ID_TR); EXPECT(click(ID_SELL), 1); EXPECT(G.tr_n, 4); EXPECT(overlay, OV_TRINKETS); click(ID_BACK); // before a fight
    click(ID_PLAYB); click(ID_TRINK); click(ID_TR + 1); EXPECT(click(ID_SELL), 1); EXPECT(G.tr_n, 3); click(ID_BACK); wait_idle(); // while cards are dealt
    G.goal = 1; int t; double v; sel_exact(best_mask(&t, &v)); click(ID_PLAY); for (int i = 0; i < 400 && phase != PH_SCORE; i++) idle(1); idle(10);
    click(ID_TRINK); click(ID_TR); int m = G.money; EXPECT(click(ID_SELL), 1); EXPECT(G.tr_n, 2); EXPECT(G.money > m, 1); EXPECT(vtr_n, 3); click(ID_BACK); EXPECT(phase, PH_SCORE); // while a hand scores
    for (int i = 0; i < 2000 && screen != SC_CASH; i++) idle(1); EXPECT(vtr_n, 2);
    idle(300); EXPECT(click(ID_TRINK), 1); click(ID_TR); click(ID_SELL); EXPECT(G.tr_n, 1); click(ID_BACK); click(ID_COLLECT); EXPECT(screen, SC_SHOP);
    FILL(5); G.money = 50; G.shop[0] = (Offer){OF_TRINKET, SPR_T_WINE, 0, 4}; click(ID_ITEM); click(ID_BUY); // full: sell one, then the same item is still chosen
    EXPECT(overlay, OV_TRINKETS); EXPECT(G.money, 50); click(ID_TR + 2); shot("host/build/shots", "30_noroom"); click(ID_SELL); EXPECT(overlay, OV_NONE); EXPECT(pick, 0); click(ID_BUY); EXPECT(G.tr_n, 5); EXPECT(G.tr[4].id, SPR_T_WINE);
    G.packs[0] = (Offer){OF_PACK, PK_TRINKET, 0, 6}; click(ID_ITEM + 3); click(ID_BUY); EXPECT(screen, SC_PACK); click(ID_ITEM + 1); int want = pack_offer[1].id; shot("host/build/shots", "31_pack");
    if (pack_offer[1].ed == ED_HOLLOW) pack_offer[1].ed = 0;
    click(ID_TAKE); EXPECT(overlay, OV_TRINKETS); click(ID_BACK); EXPECT(screen, SC_PACK); EXPECT(pick, 1); click(ID_TAKE); click(ID_TR); click(ID_SELL); EXPECT(pick, 1); click(ID_TAKE); EXPECT(screen, SC_SHOP); EXPECT(G.tr[4].id, want);
    printf("selling: %s\n", bad ? "FAILED" : "ok"); return bad;
}
// one of two players on a real server: versus NAME SEED SERVER [CODE [DIR for pictures]]; without a code (or with -) it opens the room and prints the code
static void versus(int seed, const char *server, const char *code, const char *dir)
{
    stuck_at = net_ms() + 45000; game_init(seed); srand(seed); smart = (seed & 1) ^ !!code; strcpy(net_host, server); click(ID_ONLINE); idle(3); if (dir) shot(dir, "40_net");
    if (!code) click(ID_HOST);
    else { click(ID_JOIN); for (int i = 0; i < 4; i++) for (int k = 0; k < 40; k++) if (klab[k][0] == code[i]) { click(ID_KEY + k); break; } if (dir) shot(dir, "41_keys"); click(ID_KOK); }
    for (int i = 0; screen != SC_LOBBY; i++) { idle(1); usleep(1000); if (i > 9000) die("no room"); }
    if (!code) { printf("CODE %s\n", room_code()); fflush(stdout); if (dir) shot(dir, "42_alone"); me.opt[O_LIVES] = 3; me.opt[O_FROM] = 1 + seed % 3; me.opt[O_FAIL] = seed / 3 & 1; me.opt[O_DECK] = seed % DECK_COUNT; }
    int last_lap = 0, shots = 0;
    for (long guard = 0; screen != SC_VSOVER; guard++) {
        if (guard > 200000) die("versus never ends");
        if (getenv("VANISH") && code && VS.lap == 3) { printf("VANISHED\n"); _exit(0); }
        if (getenv("GIVEUP") && code && VS.lap == 3 && screen == SC_BLIND) { step((Input){BTN_START}, 0); click(ID_QUIT); if (screen != SC_TITLE || VS.on || vs_losses != 1) die("giving up"); printf("GAVE UP\n"); return; }
        if (getenv("SLOW")) for (int i = 0; i < 120; i++) { idle(1); usleep(1000); }
        if (vs_can_claim()) { printf("CLAIM after %d ms\n", away_ms()); if (dir) shot(dir, "51_claim"); if (!click(ID_CLAIM)) die("claim"); continue; }
        if (screen == SC_LOBBY) { idle(1); usleep(1000); if (!code && him.ver) { if (dir) { for (int i = 0; i < 200; i++) { idle(1); usleep(1000); } shot(dir, "43_lobby"); } click(ID_START); } }
        else if (screen == SC_BLIND) {
            if (VS.lap != last_lap) { last_lap = VS.lap; printf("LAP %d boss %d loot %d %d\n", VS.lap, G.boss, G.loot[0], G.loot[1]); }
            if (duel() && vs_is_ready()) { if (dir && !(shots & 1)) { shots |= 1; for (int i = 0; i < 90; i++) { idle(1); usleep(1000); } shot(dir, "44_ready"); } idle(1); usleep(1000); continue; }
            if (dir && !(shots & 2)) { shots |= 2; for (int i = 0; i < 90; i++) { idle(1); usleep(1000); } shot(dir, "45_alone"); }
            int d = duel(), lap = VS.lap; click(ID_PLAYB); if (d) continue;
            if (dir && !(shots & 4)) { shots |= 4; wait_idle(); idle(40); shot(dir, "46_blind"); }
            (void)lap;
        } else if (screen == SC_PLAY) {
            int d = !!me.fight, lap = VS.lap;
            if (d && dir && !(shots & 8)) { shots |= 8; wait_idle(); idle(20); usleep(400000); idle(20); shot(dir, "47_duel"); }
            bot_round(); if (d) printf("DUEL %d mine %.0f his %.0f result %d\n", lap, me.last_score, him.last >= lap ? him.last_score : him.score, vs.out);
        } else if (screen == SC_CASH) { idle(200); if (dir && VS.result == VR_DUEL_LOST && !(shots & 16)) { shots |= 16; shot(dir, "48_cash"); } click(ID_COLLECT); if (screen == SC_SHOP) printf("SHOP %d.%d packs %d %d\n", VS.lap, G.blind, G.packs[0].id, G.packs[1].id); }
        else if (screen == SC_SHOP) { if (dir && !(shots & 32)) { shots |= 32; shot(dir, "49_shop"); } if (smart) smart_shop(); for (int i = 2; i >= 0; i--) if (shop_item(i)->kind && can_pay(offer_cost(shop_item(i)))) { click(ID_ITEM + i); click(ID_BUY); if (overlay) click(ID_BACK); } click(ID_LEAVE); }
        else die("versus screen");
    }
    for (int i = 0; i < 600; i++) { idle(1); usleep(1000); }
    if (dir) shot(dir, "50_over");
    printf("END won %d lives %d his %d lap %d waited %d\n", vs.won, me.lives, vs.his_lives, VS.lap, waited); click(ID_AGAIN); idle(5); if (screen != SC_LOBBY) die("lobby"); // ready for a rematch
    for (int i = 0; i < 800; i++) { idle(1); usleep(1000); }
    room_close();
}
// video LOG: plays a few fights at a human pace; the pictures go to standard output (see host/video.py)
static void vtap(int x, int y)
{
    int x0 = pen_x, y0 = pen_y, n = 9 + (abs(x - x0) + abs(y - y0)) / 14; for (int i = 1; i <= n; i++) { int e = isin(256 * i / n); pen_x = x0 + (x - x0) * e / 256; pen_y = y0 + (y - y0) * e / 256; pen_t = 25; idle(1); }
    pen_down = 1; for (int i = 0; i < 5; i++) { pen_t = 25; step((Input){0, 0, 1, x, y}, 0); film_step(); } pen_down = 0; idle(4);
}
static void vclick(int id) { build(); for (int i = 0; i < B_n; i++) if (B[i].id == id && B[i].en) { vtap(B[i].x + B[i].w / 2, B[i].y + B[i].h / 2); return; } fprintf(stderr, "video: no button %d on screen %d phase %d\n", id, screen, phase); exit(1); }
static void vsel(int mask) { for (int i = 0; i < G.hand_n; i++) if ((mask ^ sel_mask) >> i & 1) vtap(hand_x(i) + (i == G.hand_n - 1 ? 13 : 5), 128); if (sel_mask != mask) fprintf(stderr, "video: selected %x, wanted %x\n", sel_mask, mask); }
static void vplay(int mask) { vsel(mask); idle(14); vclick(ID_PLAY); for (int i = 0; i < 1500 && screen == SC_PLAY && phase != PH_IDLE; i++) idle(1); }
static int vbest(void) { int t; double w; return best_mask(&t, &w); }
static void vtrinkets(const uint8_t *t, int n) { G.tr_n = n; for (int i = 0; i < n; i++) G.tr[i] = (Trinket){t[i], i % 4, 0, 0, trinket_start(t[i])}; }
static void vfoe(int who, int ante) { G.ante = ante; G.score = 0; G.blind = 2; G.boss = who; sync_view(); go(SC_BLIND); }
static int hands_needed(uint32_t seed) // with the best hand every time
{
    static Run was; was = G; G.rng = seed; round_start(); int n = 0; double got = 0; while (n < 4 && got < G.goal) { int m = vbest(), s[5], k = 0; for (int i = 0; i < G.hand_n; i++) if (m >> i & 1) s[k++] = i; if (!k) { n = 9; break; } rules_play(s, k); got += ev_score; n++; while (G.hand_n < hand_size() && G.draw_n) G.hand[G.hand_n++] = G.draw[--G.draw_n]; }
    G = was; return got >= G.goal || n > 4 ? n : 9;
}
static void video(const char *log)
{
    static const uint8_t T[] = {SPR_T_KEY, SPR_T_LANTERN, SPR_T_BOOK, SPR_T_SKULL, SPR_T_RING_PAIR}, WHO[] = {SPR_B_HELLION, SPR_B_ORBEYES, SPR_B_BOG, SPR_B_LICH, SPR_B_SHADE, SPR_B_MOUTH, SPR_B_TOLL, SPR_B_STATUE, SPR_B_SERPENT, SPR_B_FIEND};
    FILE *out = stdout, *lg = fopen(log, "w"); if (!lg) { perror(log); exit(1); } setvbuf(out, 0, _IOFBF, 1 << 20); vid = out; vid_log = lg;
    #define MARK(s) fprintf(stderr, "%6.1f s  %s\n", vid_n / 60., s)
    MARK("title"); game_init(77); G.deck_n = 0; idle(230); vclick(ID_NEW); idle(70); vclick(ID_START); idle(130);
    for (uint32_t s = 1; s < 4000; s++) if (hands_needed(s * 7919) == 2) { G.rng = s * 7919; break; }
    MARK("skeleton"); vclick(ID_PLAYB); idle(330); while (screen == SC_PLAY) { vplay(vbest()); idle(50); } idle(150); vclick(ID_COLLECT); idle(90);
    MARK("shop"); vclick(ID_ITEM); idle(90); if (can_pay(offer_cost(shop_item(0)))) { vclick(ID_BUY); idle(70); }
    MARK("vampire"); vtrinkets(T, 5); for (int i = 0; i < G.deck_n; i++) G.deck[i].enh = i % 3 ? 0 : 1 + i / 3 % 6; vfoe(SPR_B_VAMPIRE, 2); idle(150); vclick(ID_PLAYB); idle(330); vplay(1 << (G.hand_n - 1)); idle(150); G.goal = G.score + 60; while (screen == SC_PLAY) { vplay(vbest()); idle(40); } idle(60);
    for (unsigned i = 0; i < sizeof WHO; i++) { vid = 0; vid_log = 0; vfoe(WHO[i], 3 + i / 3); idle(60); vid = out; vid_log = lg; MARK(BOSS[WHO[i]].name); pen_t = 0; click(ID_PLAYB); idle(255); }
    vid = 0; vid_log = 0; vfoe(SPR_B_REAPER, 8); idle(1); vid = out; vid_log = lg; MARK("death"); idle(150); vclick(ID_PLAYB); idle(360); while (screen == SC_PLAY) { vplay(G.hands > 1 ? 1 << (G.hands & 3) | 1 : vbest()); idle(30); }
    MARK("dead"); idle(420); MARK("end"); vid_log = 0; fclose(lg); fflush(out);
}
int main(int c, char **v)
{
    if (c > 2 && !strcmp(v[1], "video")) { video(v[2]); return 0; }
    if (c > 4 && !strcmp(v[1], "versus")) {  setvbuf(stdout, 0, _IOLBF, 0); bot_name = v[2]; versus(atoi(v[3]), v[4], c > 5 && strcmp(v[5], "-") ? v[5] : 0, c > 6 ? v[6] : 0); return 0; }
    const char *m = c > 1 ? v[1] : ""; int n = c > 2 ? atoi(v[2]) : 0, seed = c > 3 ? atoi(v[3]) : 1; // trinket count for save srand(seed);
    if (!strcmp(m, "rules")) return test_rules() + test_trinkets() + test_text() + test_sell() + test_save();
    if (!strcmp(m, "film")) { // film DIR EVERY: one round from the title on
        film = v[2]; film_every = n > 3 ? atoi(v[3]) : 2; const char *d = film; film = 0; game_init(77); G.deck_n = 0; film = d; idle(50); click(ID_NEW); idle(20); click(ID_START); idle(50); click(ID_PLAYB); for (int i = 0; i < 90; i++) idle(1);
        G.tr_n = 3; for (int i = 0; i < 3; i++) G.tr[i] = (Trinket){i * 9 + 3, i, 0, 0, trinket_start(i * 9 + 3)}; G.deck[G.hand[2]].enh = ENH_GLASS; sync_view(); int t; double w; for (int i = 0; i < 4; i++) { tap(hand_x(i) + 4, 122); idle(5); } click(ID_DISC); idle(70); sel_exact(best_mask(&t, &w)); idle(14); G.goal = 60; click(ID_PLAY); for (int i = 0; i < 420 && screen == SC_PLAY; i++) idle(1); idle(50); click(ID_COLLECT); idle(70); click(ID_ITEM); idle(12); click(ID_LEAVE); idle(50); return 0; }
    if (!strcmp(m, "foe")) { // foe DIR WHO: a fight against opponent WHO: sits down, slams the table, a weak hand, a strong one, burns; then the same one wins
        const char *d = v[2]; int who = atoi(v[3]); for (int go2 = 0; go2 < 2; go2++) {
            game_init(5 + who); G.deck_n = 0; click(ID_NEW); click(ID_START); if (who == SPR_B_WIGHT) G.blind = 1; else if (who != SPR_B_SKEL) { G.blind = 2; G.boss = who; } go(SC_BLIND); film_every = 6; film = d; idle(go2 ? 1 : 60); click(ID_PLAYB); idle(go2 ? 200 : 260); int t; double w;
            if (!go2) { G.goal = 1e6; sel_exact(1); click(ID_PLAY); wait_idle(); idle(60); G.goal = G.score + 60; sel_exact(best_mask(&t, &w)); idle(20); click(ID_PLAY); for (int i = 0; i < 400 && screen == SC_PLAY; i++) idle(1); }
            else { G.goal = 1e9; G.hands = 1; idle(60); sel_exact(1); click(ID_PLAY); for (int i = 0; i < 400 && screen == SC_PLAY; i++) idle(1); idle(190); } film = 0; } return 0; }
    if (!strcmp(m, "shots")) { shots(v[2]); return 0; }
    if (!strcmp(m, "save")) { // save FILE [trinkets]: a late run to put on an SD card for speed tests; 12 is as crowded as it gets
        game_init(4); click(ID_NEW); click(ID_START); static const uint8_t T[] = {SPR_T_GOURD, SPR_T_BREW, SPR_T_STAGE, SPR_T_FACES, SPR_T_SNAIL, SPR_T_GRIN, SPR_T_ELVEN, SPR_T_IDOL, SPR_T_LOCKET, SPR_T_COLLECTOR, SPR_T_NOVA, SPR_T_TURTLE};
        G.ante = 7; G.tr_n = c > 3 ? seed : 12; for (int i = 0; i < G.tr_n; i++) G.tr[i] = (Trinket){T[i], i % 5, 0, 0, trinket_start(T[i])};
        G.money = 60; for (int i = 0; i < G.deck_n; i++) G.deck[i].enh = i % ENH_COUNT; sync_view(); save_run(0);
        FILE *f = fopen(v[2], "wb"); if (!f || fwrite(&SV, 1, sizeof SV, f) != sizeof SV) return 1; fclose(f); return 0;
    }
    smart = !strcmp(m, "smart");
    if (!strcmp(m, "bot") || smart) {
        verify = c > 4 && *v[4] == 'v'; bot_stake = c > 4 && !verify ? atoi(v[4]) : 0;
        int hist[12] = {0}, wins = 0; for (int i = 0; i < n; i++) { int a, w; run_bot(seed * 1000 + i, i % DECK_COUNT, &a, &w); hist[a > 11 ? 11 : a]++; wins += w; }
        printf("runs %d wins %d | died/ended at ante:", n, wins); for (int i = 1; i < 10; i++) printf(" %d:%d", i, hist[i]); puts(""); return 0;
    }
    if (!strcmp(m, "fuzz")) {
        verify = c > 4; game_init(seed); int tx = 0, ty = 0, hold = 0; int visits[16] = {0};
        for (int i = 0; i < n; i++) {
            Input in = {0}; if (hold > 0) { hold--; tx += rand() % 21 - 10; } else if (rand() % 4 == 0) { hold = rand() % 6; tx = rand() % 256; ty = rand() % 192; }
            if (hold > 0) { in.touching = 1; in.tx = tx < 0 ? 0 : tx > 255 ? 255 : tx; in.ty = ty; } if (rand() % 5 == 0) in.pressed = in.held = 1u << rand() % 12;
            int calm = screen == SC_PLAY ? phase == PH_IDLE : screen == SC_SHOP || screen == SC_BLIND;
            if (calm && rand() % 1500 == 0) G.money += 30;
            if (calm && rand() % 300 == 0) { Offer o = {OF_TRINKET, rand() % SPR_T_COUNT, rand() % 8 ? 0 : rand() % 5}; if (gain(&o) && G.tr_n) { sell_trinket(rand() % G.tr_n); pick = -1; } sync_view(); touched = 2; }
            if (calm && rand() % 300 == 0) { Offer o = {OF_CONS, rand() % CONS_COUNT}; gain(&o); touched = 2; }
            if (screen == SC_PLAY && calm) { if (rand() % 300 == 0) { G.score = G.goal; touched = 2; } if (G.hands < 2) { G.hands = 4; touched = 2; } }
            if (i % 20000 == 19999) { G.ante += 4; touched = 2; }
            step(in, i % 16 == 0); visits[screen]++;
        }
        printf("fuzz ok, frames per screen:"); for (int i = 0; i < 11; i++) printf(" %d", visits[i]); printf(" | ante %d\n", G.ante); return 0;
    }
    return 1;
}
