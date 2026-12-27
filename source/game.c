#include "game.h"
#include "gfx.h"
#include "rules.h"
#include "net.h"
#include "assets.h"
#include "looks.h"
#include <stdlib.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

enum { SC_TITLE, SC_DECK, SC_HELP, SC_BLIND, SC_PLAY, SC_CASH, SC_SHOP, SC_PACK, SC_OVER, SC_WIN, SC_FOUND, SC_NET, SC_KEYS, SC_LOBBY, SC_VSOVER };
enum { OV_NONE, OV_TRINKETS, OV_PILE, OV_HANDS, OV_PAUSE };
enum { PH_DEAL, PH_IDLE, PH_FLY, PH_SCORE, PH_COUNT, PH_AFTER, PH_WON, PH_WAIT };
#define WHITE RGB(31, 31, 31)
#define INK   RGB(2, 1, 3)
#define PANEL RGB(7, 5, 9)
#define PANEL2 RGB(11, 7, 12)
#define LINE  RGB(15, 11, 13)
#define DIM   RGB(21, 19, 20)
#define BLUE  RGB(6, 14, 25)
#define RED   RGB(26, 5, 7)
#define GREEN RGB(7, 20, 11)
#define GOLD  RGB(31, 24, 6)
#define AMBER RGB(25, 13, 4)
#define VIOLET RGB(16, 8, 22)
#define GREY  RGB(12, 12, 16)

typedef struct { uint32_t magic; int wins, best_ante, runs; double best; int speed, stakes; uint8_t seen[32], deck_won[16]; } Stats;
// speed: 0..3 = 1x 2x 4x 8x; stakes: how many more than the first are open; deck_won: 1 + the hardest stake won with that deck
static struct { Stats st; Run run; } SV; // the statistics come first, so a new version of the game can still read them
#define MAGIC 0x444D4134u

int game_shake;
static int aframe, touched = 1; // frame number the drawing code animates with; input since the last draw
static int screen, overlay, frame, phase, timer, ev_i, has_run, deck_choice, sel_mask, cursor, consel = -1, pick = -1, by_suit;
static int drag = -1, tdown, tstart_x, tstart_y, tlast_x, tlast_y, tmoved, saved_soul;
static int focus = -1, use_keys, cash_n, pack_id, pack_n;
static int col_page, stake_choice, opened_stake;
static CashLine cashl[MAXCASH];
static Offer pack_offer[3];
static char note[64]; static int note_t;
// what the top screen shows while a hand is being scored
static Trinket vtr[MAXTR]; static int vtr_n, vmoney, vdisabled, tr_pop[MAXTR], card_pop[5], held_pop[MAXHAND];
static Card pc[5]; static int pc_n, pc_break;
static double vchips, vmult, vscore, count_from;
static int vtype = -1;
static int16_t cx[MAXDECK], cy[MAXDECK];            // hand card positions, 1/8 px
typedef struct { int x, y, t, top; char s[16]; uint16_t c; } Pop; static Pop pops[10];
typedef struct { int x, y, vx, vy, on, ang, va, top; Card c; } Fly; static Fly fly[16];

// ------------------------------------------------------------------ helpers
static const int8_t SIN[16] = {0, 1, 1, 2, 2, 2, 1, 1, 0, -1, -1, -2, -2, -2, -1, -1};
static int bob(int k) { return SIN[((aframe >> 3) + k * 3) & 15] / 2; }
static void say(const char *s) { snprintf(note, sizeof note, "%s", s); note_t = 110; }
static void tell(void) { if (rules_msg[0]) { say(rules_msg); note_t = 170; rules_msg[0] = 0; } } // what the trinkets just did
static void err(const char *s) { say(s); plat_sfx(SFX_SHOVE, 70); }
static void pop(int top, int x, int y, const char *s, uint16_t c)
{
    for (int i = 0; i < 10; i++) { // make room: a fresh neighbour moves up, an older one goes away
        int dx = pops[i].x - x; if (!pops[i].t || pops[i].top != top || dx > 26 || dx < -26) continue;
        if (pops[i].t > 26 && pops[i].y > y - 28) pops[i].y -= 13; else pops[i].t = 0;
    }
    int o = 0; for (int i = 0; i < 10; i++) { if (!pops[i].t) { o = i; break; } if (pops[i].t < pops[o].t) o = i; }
    pops[o] = (Pop){x, y, 40, top, "", c}; snprintf(pops[o].s, 16, "%s", s);
}
static int sel_list(int *out) { int n = 0; for (int i = 0; i < G.hand_n; i++) if (sel_mask >> i & 1) out[n++] = i; return n; }
static int seen(int id) { return SV.st.seen[id >> 3] >> (id & 7) & 1; }
static int seen_count(void) { int n = 0; for (int i = 0; i < SPR_T_COUNT; i++) n += seen(i); return n; }
static uint32_t checksum(const Run *r) { uint32_t s = 7; const uint8_t *p = (const uint8_t *)r; for (unsigned i = 0; i < offsetof(Run, sum); i++) s = s * 31 + p[i]; return s; }
static void save_run(int resume)
{
    if (VS.on) return; // a match can't be put away for later, and leaves the saved solo run alone
    G.resume = resume; G.magic = MAGIC; G.sum = checksum(&G); SV.run = G; SV.st.magic = MAGIC; has_run = 1;
    if (G.ante > SV.st.best_ante) SV.st.best_ante = G.ante;
    plat_save(&SV, sizeof SV);
}
static void end_run(void)
{
    if (G.best > SV.st.best) SV.st.best = G.best;
    if (G.ante > SV.st.best_ante) SV.st.best_ante = G.ante;
    SV.run.magic = 0; has_run = 0; plat_save(&SV, sizeof SV);
}

// ------------------------------------------------------------------ immediate-mode buttons
enum { ST_BTN, ST_BOX };
typedef struct { int id, x, y, w, h, en, style; const char *s; uint16_t c; } Btn;
static Btn B[56]; static int B_n;
enum { ID_NEW = 1, ID_CONT, ID_HELP, ID_BACK, ID_PREV, ID_NEXT, ID_START, ID_PLAYB, ID_SKIP, ID_PLAY, ID_DISC, ID_SRANK, ID_SSUIT, ID_TRINK, ID_PILE,
       ID_HANDS, ID_USE, ID_SELLC, ID_BUY, ID_REROLL, ID_LEAVE, ID_TAKE, ID_COLLECT, ID_SELL, ID_LEFT, ID_RIGHT, ID_QUIT, ID_ENDLESS, ID_SPEED, ID_FOUND, ID_SPREV, ID_SNEXT,
       ID_CONS = 40, ID_ITEM = 50, ID_TR = 60, ID_COL = 80,
       ID_ONLINE = 110, ID_HOST, ID_QUICK, ID_JOIN, ID_ADDR, ID_WIFI, ID_AGAIN, ID_CLAIM, ID_KDEL, ID_KLOW, ID_KOK, ID_OPT = 125, ID_AP = 140, ID_TAUNT = 146, ID_KEY = 150 };
enum { PAGE = 21 }; // trinkets on a page of the collection
static void btn(int id, int x, int y, int w, int h, const char *s, uint16_t c, int en) { B[B_n++] = (Btn){id, x, y, w, h, en, ST_BTN, s, c}; }
static void box(int id, int x, int y, int w, int h) { B[B_n++] = (Btn){id, x, y, w, h, 1, ST_BOX, 0, 0}; }

enum { HANDY = 103, HANDS_Y0 = 41, HANDS_Y1 = 160 }; // the hand cards; between these lines only cards and texts are drawn
static int hand_x(int i)
{
    int n = G.hand_n, step = n > 1 ? (248 - CW) / (n - 1) : 0; if (step > 30) step = 30;
    return 128 - (step * (n - 1) + CW) / 2 + i * step;
}
static Offer *shop_item(int i) { return i < 3 ? &G.shop[i] : i < 5 ? &G.packs[i - 3] : &G.relic; }
static int shop_x(int i) { return i < 3 ? 5 + i * 38 : i < 5 ? 133 + (i - 3) * 38 : 216; }
static const uint8_t BACK[DECK_COUNT] = {1, 0, 3, 8, 4, 5, 2, 7, 6};
static int pack_x(int i) { return 128 - pack_n * 27 + 10 + i * 54; }
static int tr_x(int i, int n, int x0, int w) { int step = n > 1 ? (w - 34) / (n - 1) : 0; if (step > 36) step = 36; return x0 + i * step; }
// where consumable i is, and how much of it can be touched (they overlap when there are many)
static int cons_step(void) { int n = max_cons() > G.cons_n ? max_cons() : G.cons_n; return n > 3 ? 74 / (n - 1) : 36; }
static int cons_x(int i) { return 4 + i * cons_step(); }
static void cons_boxes(int y) { for (int i = 0; i < G.cons_n; i++) box(ID_CONS + i, cons_x(i), y, i == G.cons_n - 1 || cons_step() > 34 ? 34 : cons_step(), 34); }

static const char *const TAUNT[] = {"Hurry up!", "Nice hand.", "Ha ha ha!", "Good game."};
static char lab[6][28];
static void vs_build(void); static int vs_can_claim(void), vs_is_ready(void);
static void build(void)
{
    B_n = 0;
    if (overlay == OV_TRINKETS) {
        for (int i = 0; i < G.tr_n; i++) { int x = tr_x(i, G.tr_n, 5, 246), w = tr_x(i + 1, G.tr_n, 5, 246) - x; box(ID_TR + i, x, 22, i == G.tr_n - 1 || w > 34 ? 34 : w, 42); }
        int ok = pick >= 0 && pick < G.tr_n;
        btn(ID_LEFT, 6, 124, 56, 24, "< Move", BLUE, ok && pick > 0); btn(ID_RIGHT, 66, 124, 56, 24, "Move >", BLUE, ok && pick < G.tr_n - 1);
        if (ok) sprintf(lab[0], "Sell $%d", sell_value(&G.tr[pick]));
        btn(ID_SELL, 146, 124, 104, 24, ok ? lab[0] : "Sell", AMBER, ok); btn(ID_BACK, 78, 160, 100, 26, "Back", GREY, 1); return;
    }
    if (overlay == OV_PILE) { btn(ID_HANDS, 20, 162, 100, 26, "Poker hands", BLUE, 1); btn(ID_BACK, 136, 162, 100, 26, "Back", GREY, 1); return; }
    if (overlay == OV_HANDS) { btn(ID_PILE, 20, 164, 100, 24, "Deck", BLUE, 1); btn(ID_BACK, 136, 164, 100, 24, "Back", GREY, 1); return; }
    static const char *const SPD[] = {"1x", "2x", "4x", "8x"};
    if (overlay == OV_PAUSE) { sprintf(lab[0], "Game speed: %s", SPD[SV.st.speed]); btn(ID_SPEED, 68, 164, 120, 24, lab[0], AMBER, 1); btn(ID_BACK, 68, 62, 120, 28, "Resume", GREEN, 1); btn(ID_PILE, 68, 96, 120, 28, "Deck and hands", BLUE, 1); btn(ID_QUIT, 68, 130, 120, 28, VS.on ? "Give up the match" : "Quit to title", RED, 1);
        if (VS.on) for (int i = 0; i < 4; i++) btn(ID_TAUNT + i, i & 1 ? 194 : 2, 62 + i / 2 * 34, 60, 28, TAUNT[i], VIOLET, 1);
        return; }
    switch (screen) {
    case SC_TITLE:
    {
        int y = has_run ? 6 : 16, d = has_run ? 34 : 39; if (has_run) { btn(ID_CONT, 58, y, 140, 29, "Continue", GREEN, 1); y += d; }
        btn(ID_NEW, 58, y, 140, 29, "New run", RED, 1); btn(ID_ONLINE, 58, y + d, 140, 29, "Versus online", AMBER, 1); btn(ID_FOUND, 58, y + 2 * d, 140, 29, "Collection", VIOLET, 1); btn(ID_HELP, 58, y + 3 * d, 140, 29, "How to play", BLUE, 1); break;
    }
    case SC_NET: case SC_KEYS: case SC_LOBBY: case SC_VSOVER: vs_build(); break;
    case SC_FOUND:
        for (int i = 0; i < PAGE && col_page * PAGE + i < SPR_T_COUNT; i++) box(ID_COL + i, 6 + i % 7 * 35, 3 + i / 7 * 35, 34, 34);
        btn(ID_PREV, 6, 165, 60, 24, "< L", BLUE, 1); btn(ID_BACK, 78, 165, 100, 24, "Back", GREY, 1); btn(ID_NEXT, 190, 165, 60, 24, "R >", BLUE, 1); break;
    case SC_DECK: btn(ID_PREV, 14, 40, 34, 40, "<", BLUE, 1); btn(ID_NEXT, 208, 40, 34, 40, ">", BLUE, 1);
        btn(ID_SPREV, 14, 107, 34, 26, "<", AMBER, stake_choice > 0); btn(ID_SNEXT, 208, 107, 34, 26, ">", AMBER, stake_choice < STAKES - 1);
        btn(ID_START, 68, 142, 120, 26, "Deal me in", RED, 1); btn(ID_BACK, 68, 172, 120, 17, "Back", GREY, 1); break;
    case SC_HELP: btn(ID_BACK, 78, 164, 100, 24, "Back", GREY, 1); break;
    case SC_BLIND: btn(ID_PLAYB, 8 + G.blind * 82, 122, 76, 24, !duel() ? "Fight" : vs_is_ready() ? "Wait..." : "Ready", duel() && vs_is_ready() ? GREY : RED, 1);
        if (vs_can_claim()) btn(ID_CLAIM, 8 + G.blind * 82, 148, 76, 18, "Claim the win", GOLD, 1);
        if (G.blind < 2) btn(ID_SKIP, 8 + G.blind * 82, 149, 76, 16, "Skip for loot", GREY, 1);
        btn(ID_TRINK, 8, 170, 76, 19, "Trinkets", VIOLET, 1); btn(ID_PILE, 90, 170, 76, 19, "Deck", BLUE, 1); btn(ID_HANDS, 172, 170, 76, 19, "Hands", BLUE, 1); break;
    case SC_PLAY: {
        int idle = phase == PH_IDLE; if (vs_can_claim()) btn(ID_CLAIM, 78, 84, 100, 22, "Claim the win", GOLD, 1);
        cons_boxes(3);
        btn(ID_TRINK, 118, 4, 62, 16, "Trinkets", VIOLET, 1); btn(ID_HANDS, 118, 22, 62, 16, "Hands", BLUE, 1); box(ID_PILE, 224, 3, 28, 36); btn(ID_SPEED, 184, 22, 34, 16, SPD[SV.st.speed], AMBER, 1);
        if (consel >= 0 && consel < G.cons_n) { btn(ID_USE, 206, 44, 44, 17, "Use", GREEN, idle); btn(ID_SELLC, 206, 63, 44, 14, "Sell $1", AMBER, idle); }
        sprintf(lab[0], "Play %d", G.hands); sprintf(lab[1], "Discard %d", G.discards);
        btn(ID_PLAY, 4, 160, 72, 28, lab[0], BLUE, idle && sel_mask); btn(ID_SRANK, 80, 160, 46, 28, "Rank", AMBER, 1);
        btn(ID_SSUIT, 130, 160, 46, 28, "Suit", AMBER, 1); btn(ID_DISC, 180, 160, 72, 28, lab[1], RED, idle && sel_mask && G.discards > 0); break;
    }
    case SC_CASH: btn(ID_COLLECT, 92, 156, 156, 30, "Collect", AMBER, timer <= 0); btn(ID_TRINK, 8, 156, 76, 30, "Trinkets", VIOLET, timer <= 0); break;
    case SC_SHOP:
        for (int i = 0; i < 6; i++) if (shop_item(i)->kind) box(ID_ITEM + i, shop_x(i), 5, 34, 42);
        cons_boxes(114);
        if (pick >= 0 && shop_item(pick)->kind) { sprintf(lab[0], "Buy $%d", offer_cost(shop_item(pick))); btn(ID_BUY, 196, 74, 54, 28, lab[0], GREEN, can_pay(offer_cost(shop_item(pick)))); }
        if (consel >= 0 && consel < G.cons_n) { btn(ID_USE, 196, 70, 54, 18, "Use", GREEN, 1); btn(ID_SELLC, 196, 90, 54, 15, "Sell $1", AMBER, 1); }
        sprintf(lab[1], "Reroll $%d", reroll_cost());
        btn(ID_TRINK, 118, 114, 64, 16, "Trinkets", VIOLET, 1); btn(ID_PILE, 118, 132, 64, 16, "Deck", BLUE, 1);
        btn(ID_REROLL, 186, 114, 66, 34, lab[1], AMBER, can_pay(reroll_cost())); btn(ID_LEAVE, 48, 158, 160, 30, "Next opponent", RED, 1); break;
    case SC_PACK:
        for (int i = 0; i < pack_n; i++) box(ID_ITEM + i, pack_x(i), 26, 34, 42);
        btn(ID_TAKE, 90, 150, 76, 28, "Take", GREEN, pick >= 0); btn(ID_SKIP, 172, 150, 76, 28, "Skip", GREY, 1); btn(ID_TRINK, 8, 150, 76, 28, "Trinkets", VIOLET, 1); break;
    case SC_WIN: btn(ID_ENDLESS, 48, 80, 160, 30, "Keep going (endless)", GREEN, 1); btn(ID_QUIT, 48, 118, 160, 30, "Rest in peace", GREY, 1); break;
    case SC_OVER: btn(ID_NEW, 58, 90, 140, 30, "New run", RED, timer <= 0); btn(ID_QUIT, 58, 128, 140, 30, "Title", GREY, timer <= 0); break;
    }
}

static int poll(const Input *in, int tpress)
{
    build();
    if (tpress) for (int i = 0; i < B_n; i++) {
        Btn *b = &B[i];
        if (in->tx >= b->x && in->tx < b->x + b->w && in->ty >= b->y && in->ty < b->y + b->h) { use_keys = 0; focus = b->id; if (b->en) return b->id; plat_sfx(SFX_SHOVE, 70); return 0; }
    }
    if (screen == SC_PLAY && !overlay) return 0; // this screen has its own keys
    int fi = -1; for (int i = 0; i < B_n; i++) if (B[i].id == focus && B[i].en) fi = i;
    uint32_t p = in->pressed;
    int dx = !!(p & BTN_RIGHT) - !!(p & BTN_LEFT), dy = !!(p & BTN_DOWN) - !!(p & BTN_UP);
    if (dx || dy || (p & BTN_A)) {
        int was = use_keys; use_keys = 1;
        if (fi < 0 || !was) { if (fi < 0) for (int i = 0; i < B_n; i++) if (B[i].en) { fi = i; break; } if (fi >= 0) focus = B[fi].id; return 0; }
        if (p & BTN_A) return focus;
        int best = 1 << 30, bi = -1, fx = B[fi].x + B[fi].w / 2, fy = B[fi].y + B[fi].h / 2;
        for (int i = 0; i < B_n; i++) if (i != fi && B[i].en) {
            int ax = B[i].x + B[i].w / 2 - fx, ay = B[i].y + B[i].h / 2 - fy, along = dx ? ax * dx : ay * dy, off = dx ? ay : ax;
            if (along <= 3) continue;
            int d = along + (off < 0 ? -off : off) * 2; if (d < best) { best = d; bi = i; }
        }
        if (bi >= 0) { focus = B[bi].id; plat_sfx(SFX_SLIDE2, 130); }
    }
    if (p & BTN_B) for (int i = 0; i < B_n; i++) if (B[i].id == ID_BACK) return ID_BACK;
    return 0;
}

// ------------------------------------------------------------------ flow
static int since, enter, enter_top;
static int family(int s) { return s == SC_TITLE || s == SC_DECK || s == SC_HELP || s == SC_FOUND || s == SC_NET || s == SC_KEYS ? 0 : s == SC_OVER || s == SC_WIN ? 1 : s == SC_LOBBY || s == SC_VSOVER ? 2 : 3; }
static void go(int s)
{
    since = enter = 0; if (family(s) != family(screen)) enter_top = 0;
    screen = s; sel_mask = 0; overlay = 0; pick = consel = -1; focus = -1; timer = 0; tdown = 1; tmoved = 1; drag = -1;
    if (s == SC_SHOP) plat_music(1, 100);
    else if (s == SC_PLAY || s == SC_BLIND) plat_music(G.blind == 2 && s == SC_PLAY ? 2 : 0, 100);
    else if (s == SC_TITLE || s == SC_OVER) plat_music(0, 94);
}
static void sync_view(void)
{
    for (int i = 0; i < G.tr_n; i++) SV.st.seen[G.tr[i].id >> 3] |= 1 << (G.tr[i].id & 7);
    memcpy(vtr, G.tr, sizeof vtr); vtr_n = G.tr_n; vdisabled = G.disabled; vscore = G.score;
}
static void start_deal(void) { phase = PH_DEAL; timer = 6; }
static void vs_round(void);
static void begin_round(void)
{
    round_start(); vs_round(); go(SC_PLAY); sel_mask = 0; cursor = 0; pc_n = 0; vtype = -1; saved_soul = 0; sync_view(); start_deal(); plat_sfx(SFX_SHUFFLE, 100);
    memset(fly, 0, sizeof fly); tell();
}
static int16_t ca[MAXDECK], cflip[MAXDECK];
static void throw_card(int slot, int vx, int vy, int spin)
{
    int d = G.hand[slot]; for (int i = 0; i < 16; i++) if (!fly[i].on) { fly[i] = (Fly){cx[d], cy[d], vx, vy, 1, ca[d] / 16, spin, 0, G.deck[d]}; return; }
}
static void sweep_played(void); static void burst(int top, int x, int y, int n, int shape, int pal, int force);
static void do_play(void)
{
    int s[MAXHAND], n = sel_list(s); const char *e = play_error(s, n);
    if (e) { err(e); return; }
    sync_view();
    pc_n = n; pc_break = 0;
    for (int i = 0; i < n; i++) { pc[i] = G.deck[G.hand[s[i]]]; throw_card(s[i], 0, -90 - i * 8, i & 1 ? 9 : -9); }
    int was = G.deck_n; rules_play(s, n);
    for (int i = 0; i < G.hand_n; i++) if (G.hand[i] >= was) { cx[G.hand[i]] = 224 * 8; cy[G.hand[i]] = 4 * 8; } // copies come from the deck
    vtype = ev_type; hand_value(vtype, &vchips, &vmult); vscore = G.score - ev_score;
    sel_mask = 0; consel = -1; cursor = 0; ev_i = 0; phase = PH_FLY; timer = 26; plat_sfx(SFX_FAN, 100);
}
static void do_discard(void)
{
    int s[MAXHAND], n = sel_list(s); if (!n || G.discards < 1) return;
    for (int i = 0; i < n; i++) throw_card(s[i], 60 + i * 14, -20 - i * 9, 22 + i * 7);
    rules_discard(s, n); sync_view(); tell(); sel_mask = 0; consel = -1; cursor = 0; plat_sfx(SFX_SLIDE3, 100); start_deal();
}
static void sort_now(void)
{
    uint8_t keep[MAXHAND]; int n = 0; for (int i = 0; i < G.hand_n; i++) if (sel_mask >> i & 1) keep[n++] = G.hand[i];
    sort_hand(by_suit); sel_mask = 0;
    for (int i = 0; i < G.hand_n; i++) for (int j = 0; j < n; j++) if (G.hand[i] == keep[j]) sel_mask |= 1 << i;
}
static void toggle(int i)
{
    if (i < 0 || i >= G.hand_n) return;
    if (sel_mask >> i & 1) sel_mask &= ~(1 << i);
    else if (__builtin_popcount(sel_mask) < 5) sel_mask |= 1 << i;
    else { err("5 cards at most"); return; }
    plat_sfx(SFX_PLACE, sel_mask >> i & 1 ? 120 : 95);
}
static int hand_hit(int x, int y)
{
    for (int i = G.hand_n - 1; i >= 0; i--) {
        int hx = hand_x(i), hy = sel_mask >> i & 1 ? HANDY - 16 : HANDY;
        if (x >= hx && x < hx + CW && y >= hy - 4 && y < hy + CH + 6) return i;
    }
    return -1;
}
static void finish_round(void)
{
    cash_n = round_cashout(cashl); go(SC_CASH); timer = 12 * cash_n + 20; vtype = -1;
}
static void enter_shop(void) { shop_new(); go(SC_SHOP); save_run(1); }
static void enter_blind(void) { go(SC_BLIND); save_run(0); }

static void draw_trinket(FB f, int x, int y, const Trinket *t, int off);
static void panel(FB f, int x, int y, int w, int h, uint16_t c); static void ctext(FB f, int x, int y, const char *s, uint16_t c); static void logo(FB f, int y);
#include "versus.inc"
static int vs_can_claim(void) { return VS.on && is_away() && away_ms() > CLAIM_MS && (phase == PH_WAIT || (screen == SC_BLIND && duel() && vs_is_ready())); }
static int vs_is_ready(void) { return VS.on && me.ready == VS.lap; }
#include "stage.inc"
static void sweep_played(void) // the scored cards leave the table
{
    for (int k = 0; k < pc_n; k++) if (!(pc_break >> k & 1)) for (int i = 0; i < 16; i++) if (!fly[i].on) { fly[i] = (Fly){pcp[k].x - CW * 4, pcp[k].y - CH * 4, 50 + k * 9, -34 + k * 5, 1, pcp[k].ang, 14 + k * 5, 1, pc[k]}; break; }
    pc_n = 0;
}

// The trinket window can be opened at any time. While a hand is being scored the top screen keeps showing the trinkets that scored it.
static int was_pick = -1, need_room;
static void open_trinkets(void) { overlay = OV_TRINKETS; was_pick = pick; pick = focus = -1; need_room = 0; }
static void close_trinkets(void) { overlay = OV_NONE; pick = was_pick; was_pick = focus = -1; need_room = 0; }
static void sync_trinkets(void) { if (screen != SC_PLAY || phase < PH_FLY || phase > PH_COUNT) sync_view(); }
// says why something failed; if it was a lack of space, lets the player sell a trinket right away
static void refuse(const char *e)
{
    int full = !strncmp(e, "No room", 7);
    err(full ? "No room: sell a trinket first" : e); if (full) { open_trinkets(); need_room = 1; }
}

static void use_selected_cons(void)
{
    int s[MAXHAND], n = screen == SC_PLAY ? sel_list(s) : 0;
    const char *nm = cons_name(G.cons[consel]); char b[64]; snprintf(b, sizeof b, "Used %s", nm);
    const char *e = use_cons(consel, s, n);
    if (e) { refuse(e); return; }
    say(b); tell(); for (int i = 0; i < n; i++) burst(0, hand_x(s[i]) + 17, HANDY, 8, SP_TWINKLE, 3, 26); if (!n) burst(0, cons_x(consel) + 17, screen == SC_PLAY ? 20 : 131, 10, SP_TWINKLE, 3, 30); consel = -1; sel_mask = 0; plat_sfx(SFX_CHIP, 140); if (cursor >= G.hand_n) cursor = 0; sync_view();
    if (screen == SC_PLAY && G.hand_n < hand_size() && G.draw_n && n) { start_deal(); }
}

static void next_speed(void) { SV.st.speed = (SV.st.speed + 1) & 3; plat_sfx(SFX_CHIP, 100 + SV.st.speed * 20); }

static void update_play(const Input *in, int id, int tpress, int trelease)
{
    int fast = in->held & (BTN_A | BTN_B) ? 3 : 1;
    switch (phase) {
    case PH_DEAL:
        if (--timer > 0) break;
        timer = 4;
        { int h = draw_card();
          if (h >= 0) { int d = G.hand[h]; cx[d] = 220 * 8; cy[d] = 2 * 8; ca[d] = 2400; cva[d] = 0; cs[d] = 200; cflip[d] = 14; plat_sfx(SFX_SLIDE + h % 3, 100 + h * 3); break; } }
        sort_now(); phase = PH_IDLE; sync_view();
        if (!G.hand_n && (me.fight || G.score < G.goal)) { G.hands = 0; phase = PH_AFTER; timer = 10; } // deck ran dry
        break;
    case PH_FLY:
        if (timer == 14 || timer == 10 || timer == 6) plat_sfx(SFX_PLACE2, 110 - timer);
        if (--timer <= 0) { phase = PH_SCORE; timer = 1; }
        break;
    case PH_SCORE:
        timer -= fast; if (timer > 0) break;
        if (ev_i >= EV_N) { phase = PH_COUNT; timer = 45; count_from = vscore; if (ev_score > 0) { double g = foe_total(), q = g > 0 ? ev_score / g : 1; int k = q >= 1 ? 26 : 5 + (int)(q * 18); foe_hit = 10 + k / 4; look(HD_HURT, q >= .3 ? 60 : 18); plat_sfx(SFX_HURT, TALK[foe_spr()].voice + 20); burst(1, FOE_X, FOE_Y - 20, k, SP_TWINKLE, 3, 40); burst(1, FOE_X, FOE_Y - 20, k / 2, SP_DUST + 1, 5, 34); } if (ev_score >= G.goal) game_shake = 6; plat_sfx(SFX_STACK, 100); break; }
        {
            Event *e = &EV[ev_i++]; int n = vtr_n;
            vchips = e->chips; vmult = e->mult; int pit = 100 + (ev_i < 30 ? ev_i * 3 : 90);
            timer = ev_i < 6 ? 20 : ev_i < 14 ? 14 : ev_i < 30 ? 9 : ev_i < 70 ? 5 : 2;
            if (e->type == EV_CARD || e->type == EV_BREAK) { int x = FOE_X - pc_n * 17 + e->who * 34 + 17; card_pop[e->who] = 12; pop(1, x, PCY - 37, e->text, e->col); look(x < FOE_X - 12 ? HD_LEFT : x > FOE_X + 12 ? HD_RIGHT : HD_DOWN, 30); if (e->type == EV_BREAK) { pc_break |= 1 << e->who; burst(1, x, PCY, 14, SP_SPLINTER + e->who % 3, 4, 34); } else if (e->text[0]) burst(1, x, PCY - 18, e->text[0] == 'X' ? 8 : 3, SP_TWINKLE, 3, 22); }
            if (e->type == EV_TRINKET && e->who < n) { tr_pop[e->who] = 12; pop(1, tr_x(e->who, n, 78, 175) + 17, 52, e->text, e->col); burst(1, tr_x(e->who, n, 78, 175) + 17, 26, e->text[0] == 'X' ? 8 : 4, SP_TWINKLE, 3, 24); }
            if (e->type == EV_HELD && e->who < G.hand_n) { held_pop[e->who] = 12; pop(0, hand_x(e->who) + 17, 84, e->text, e->col); }
            if (e->type == EV_BASE && e->text[0]) pop(1, 164, 84, e->text, e->col);
            if (e->text[0] == 'X') game_shake = 3;
            plat_sfx(e->snd, pit);
        }
        break;
    case PH_COUNT:
        timer -= fast; if (timer < 0) timer = 0;
        vscore = timer > 10 ? count_from + (double)(long long)(ev_score * (45 - timer) / 35) : G.score;
        if (timer > 10 && timer % 4 == 0) plat_sfx(SFX_CHIP, 160 - timer);
        if (!timer) { phase = PH_AFTER; timer = 14; sweep_played(); vtype = -1; sync_view(); }
        break;
    case PH_AFTER:
        if (--timer > 0) break;
        if (me.fight && VS.on) { // a duel ends when the numbers say so, see vs_tick
            if (G.hands <= 0) { phase = PH_WAIT; timer = 0; } else start_deal();
            break;
        }
        if (G.score >= G.goal) { phase = PH_WON; timer = 84; foe_die = 1; speech.t = 0; plat_sfx(SFX_COINS, 100); plat_sfx(SFX_BURN, 100); break; }
        if (ev_score > 0 && !me.fight && G.hands > 0) { double q = ev_score / G.goal; if (q >= .34) speak(TALK[foe_spr()].ouch); else if (q < .12 && rnd(3) == 0) { speak(TALK[foe_spr()].meh); look(HD_LAUGH, 46); } }
        if (G.hands <= 0 && VS.on) { // a lost blind is no reward, not the end
            VS.result = VR_FAILED; if (me.opt[O_FAIL]) lose_life(); phase = PH_WON; timer = 90; plat_sfx(SFX_DICE, 70); break;
        }
        if (G.hands <= 0) {
            if (round_lost_saved()) { saved_soul = 1; phase = PH_WON; timer = 80; sync_view(); break; }
            end_run(); go(SC_OVER); timer = 50; plat_sfx(SFX_DICE, 60); break;
        }
        if (boss_hook()) { say("The Ghoul steals 2 cards"); plat_sfx(SFX_SHOVE, 80); }
        start_deal(); break;
    case PH_WON: if (--timer <= 0) { if (VS.on && (!me.lives || !vs.his_lives)) vs_finish(me.lives ? 1 : vs.his_lives ? 0 : 2); else finish_round(); return; } break;
    case PH_WAIT: if (id == ID_CLAIM) vs.claim = 1; break;
    }
    if (id == ID_SPEED) { next_speed(); return; }
    // sorting, looking and selecting are always allowed
    if (id == ID_SRANK || (in->pressed & BTN_L)) { by_suit = 0; sort_now(); plat_sfx(SFX_FAN, 120); }
    if (id == ID_SSUIT || (in->pressed & BTN_R)) { by_suit = 1; sort_now(); plat_sfx(SFX_FAN, 120); }
    if (id == ID_TRINK || (in->pressed & BTN_SELECT)) { open_trinkets(); return; }
    if (id == ID_HANDS) { overlay = OV_HANDS; return; }
    if (id == ID_PILE) { overlay = OV_PILE; return; }
    if (in->pressed & BTN_START) { overlay = OV_PAUSE; focus = -1; return; }
    if (phase != PH_IDLE) return;
    if (id >= ID_CONS && id < ID_CONS + MAXCONS) { consel = consel == id - ID_CONS ? -1 : id - ID_CONS; return; }
    if (id == ID_USE) { use_selected_cons(); return; }
    if (id == ID_SELLC) { sell_cons(consel); consel = -1; plat_sfx(SFX_COINS, 120); return; }
    if (id == ID_PLAY || (in->pressed & BTN_X)) { do_play(); return; }
    if (id == ID_DISC || (in->pressed & BTN_Y)) { do_discard(); return; }
    if (in->pressed & (BTN_LEFT | BTN_RIGHT) && G.hand_n) { use_keys = 1; consel = -1; cursor = (cursor + (in->pressed & BTN_RIGHT ? 1 : G.hand_n - 1)) % G.hand_n; plat_sfx(SFX_SLIDE2, 140); }
    if (in->pressed & BTN_UP && G.cons_n) { use_keys = 1; consel = (consel + 1) % G.cons_n; }
    if (in->pressed & BTN_DOWN) consel = -1;
    if (in->pressed & BTN_B) sel_mask = 0;
    if (in->pressed & BTN_A) { if (!use_keys) use_keys = 1; else if (consel >= 0) use_selected_cons(); else toggle(cursor); }
    if (tpress && !id) { drag = hand_hit(in->tx, in->ty); tmoved = 0; use_keys = 0; }
    if (drag >= 0 && drag < G.hand_n && in->touching) {
        int dx = in->tx - tstart_x; if (dx > 8 || dx < -8) tmoved = 1;
        if (tmoved) for (int i = 0; i < G.hand_n; i++) if (i != drag && in->tx >= hand_x(i) && in->tx < hand_x(i) + (i == G.hand_n - 1 ? CW : hand_x(1) - hand_x(0))) {
            int dir = i > drag ? 1 : -1; // shift one step at a time towards the stylus
            while (drag != i) {
                int j = drag + dir; uint8_t t = G.hand[j]; G.hand[j] = G.hand[drag]; G.hand[drag] = t;
                int a = sel_mask >> j & 1, b = sel_mask >> drag & 1; sel_mask &= ~(1 << j | 1 << drag); sel_mask |= b << j | a << drag; drag = j;
            }
            plat_sfx(SFX_SLIDE2, 130); break;
        }
    }
    if (trelease && drag >= 0) { if (!tmoved) toggle(drag); drag = -1; }
}

static void update_overlay(int id, const Input *in)
{
    if (id == ID_BACK || (in->pressed & BTN_START) || (overlay == OV_TRINKETS && (in->pressed & BTN_SELECT))) {
        if (overlay == OV_TRINKETS) close_trinkets(); else overlay = OV_NONE;
        sync_trinkets(); return;
    }
    if (id == ID_SPEED) next_speed();
    if (id == ID_HANDS) overlay = OV_HANDS;
    if (id == ID_PILE) overlay = OV_PILE;
    if (id == ID_QUIT) { if (VS.on) { vs_losses++; vs_store(); vs_leave(); } go(SC_TITLE); return; }
    if (id >= ID_TAUNT && id < ID_TAUNT + 4) { me.taunt = id - ID_TAUNT; me.taunt_n++; vs.dirty = 1; overlay = OV_NONE; say("Said it"); return; }
    if (id >= ID_TR && id < ID_TR + MAXTR) { pick = id - ID_TR; plat_sfx(SFX_PLACE, 110); }
    if ((id == ID_LEFT || id == ID_RIGHT) && pick >= 0) {
        int j = pick + (id == ID_LEFT ? -1 : 1); if (j < 0 || j >= G.tr_n) return;
        Trinket t = G.tr[j]; G.tr[j] = G.tr[pick]; G.tr[pick] = t;
        if (G.disabled == j) G.disabled = pick; else if (G.disabled == pick) G.disabled = j;
        pick = j; sync_trinkets(); plat_sfx(SFX_SLIDE, 110);
    }
    if (id == ID_SELL && pick >= 0) {
        sell_trinket(pick); int said = rules_msg[0]; pick = -1; sync_trinkets(); tell(); plat_sfx(SFX_COINS, 110);
        if (need_room && G.tr_n < max_trinkets()) { if (!said) note_t = 0; close_trinkets(); } // back to what the space was needed for
    }
}

static void open_pack(int slot)
{
    Offer *o = &G.packs[slot]; int c = offer_cost(o);
    if (!can_pay(c)) { err("Not enough money"); return; }
    G.money -= c; pack_id = o->id; o->kind = OF_NONE; pack_n = pack_open(pack_id, pack_offer); go(SC_PACK); tell(); plat_sfx(SFX_PACK, 100);
}

static void tick(const Input *in)
{
    frame++; if (note_t) note_t--;
    if (game_shake && frame % 3 == 0) game_shake = game_shake > 0 ? -(game_shake - 1) : -(game_shake + 1);
    int tpress = in->touching && !tdown, trelease = !in->touching && tdown;
    if (tpress) { tstart_x = in->tx; tstart_y = in->ty; }
    if (in->touching) { tlast_x = in->tx; tlast_y = in->ty; }
    tdown = in->touching;
    stage_tick();
    for (int i = 0; i < 10; i++) if (pops[i].t) { pops[i].t--; if (pops[i].t > 24) pops[i].y--; }
    for (int i = 0; i < 16; i++) { fly[i].ang += fly[i].on ? fly[i].va : 0;
        if (fly[i].on) { fly[i].x += fly[i].vx; fly[i].y += fly[i].vy; fly[i].vy += fly[i].vx ? 6 : 0; if (fly[i].x > 270 * 8 || fly[i].y > 200 * 8 || fly[i].y < -40 * 8) fly[i].on = 0; } }
    for (int i = 0; i < MAXTR; i++) if (tr_pop[i]) tr_pop[i]--;
    for (int i = 0; i < 5; i++) if (card_pop[i]) card_pop[i]--;
    for (int i = 0; i < MAXHAND; i++) if (held_pop[i]) held_pop[i]--;
    if (frame % 2 == 0) { int d = G.money - vmoney; vmoney += d > 6 || d < -6 ? d / 4 : (d > 0) - (d < 0); }
    for (int i = 0; i < G.hand_n && screen == SC_PLAY; i++) {
        int d = G.hand[i], tx = hand_x(i) * 8, ty = (HANDY + fan_y(i, G.hand_n) - (sel_mask >> i & 1 ? 16 : 0)) * 8;
        if (i == drag && tmoved) { tx = (tlast_x - CW / 2) * 8; ty = (tlast_y - 26) * 8; if (ty > 112 * 8) ty = 112 * 8; }
        cx[d] += (tx - cx[d]) / 4; cy[d] += (ty - cy[d]) / 4;
        if (tx - cx[d] < 4 && cx[d] - tx < 4) cx[d] = tx;
        if (ty - cy[d] < 4 && cy[d] - ty < 4) cy[d] = ty;
    }
    int id = poll(in, tpress);
    if (id && !(screen == SC_PLAY && !overlay) && id < ID_CONS) plat_sfx(SFX_CHIP, 110);
    if (overlay) { update_overlay(id, in); return; }
    if ((screen == SC_BLIND || screen == SC_SHOP) && (in->pressed & BTN_START)) { overlay = OV_PAUSE; focus = -1; return; }
    if (screen != SC_PLAY) {
        int owns = screen == SC_BLIND || screen == SC_SHOP || screen == SC_PACK || (screen == SC_CASH && timer <= 0);
        if (id == ID_TRINK || (owns && (in->pressed & BTN_SELECT))) { open_trinkets(); return; }
        if (id == ID_PILE) { overlay = OV_PILE; return; }
        if (id == ID_HANDS) { overlay = OV_HANDS; return; }
    }
    switch (screen) {
    case SC_TITLE:
        if (id == ID_NEW) go(SC_DECK);
        if (id == ID_HELP) go(SC_HELP);
        if (id == ID_ONLINE) { go(SC_NET); if (wifi_state() != WF_UP) wifi_begin(); }
        if (id == ID_FOUND) go(SC_FOUND);
        if (id == ID_CONT) { G = SV.run; vmoney = G.money; if (G.resume) { go(SC_SHOP); } else go(SC_BLIND); sync_view(); }
        break;
    case SC_DECK:
        if (id == ID_NEXT) deck_choice = (deck_choice + 1) % DECK_COUNT;
        if (id == ID_PREV) deck_choice = (deck_choice + DECK_COUNT - 1) % DECK_COUNT;
        if (id == ID_BACK) go(SC_TITLE);
        if (id == ID_SPREV) stake_choice--;
        if (id == ID_SNEXT) { if (stake_choice < SV.st.stakes) stake_choice++; else { err("Beat DEATH here to open the next one"); } }
        if (id == ID_START) { SV.st.runs++; run_new(SV.run.rng * 31 + frame * 2654435761u + SV.st.runs, deck_choice, stake_choice); SV.run.rng = G.rng; vmoney = G.money; sync_view(); enter_blind(); }
        break;
    case SC_HELP: if (id == ID_BACK) go(SC_TITLE); break;
    case SC_FOUND: {
        int n = (SPR_T_COUNT + PAGE - 1) / PAGE, d = (id == ID_NEXT || (in->pressed & BTN_R)) - (id == ID_PREV || (in->pressed & BTN_L));
        if (d) { col_page = (col_page + d + n) % n; pick = -1; plat_sfx(SFX_SLIDE2, 110); }
        else if (id >= ID_COL && id < ID_COL + PAGE) { pick = col_page * PAGE + id - ID_COL; plat_sfx(SFX_PLACE, 110); }
        if (id == ID_BACK) go(SC_TITLE);
        break;
    }
    case SC_BLIND:
        if (id == ID_PLAYB && duel()) vs_ready();
        else if (id == ID_CLAIM) vs_finish(1);
        else if (id == ID_PLAYB) begin_round();
        else if (id == ID_SKIP) { char m[64]; skip_blind(m, sizeof m); sync_view(); enter_blind(); say(m); note_t = 200; plat_sfx(SFX_COINS, 100); }
        break;
    case SC_PLAY: update_play(in, id, tpress, trelease); break;
    case SC_CASH:
        if (timer > 0) { timer--; if (timer > 20 && timer % 12 == 0) plat_sfx(SFX_CHIP2, 140 - timer / 3); }
        if (id == ID_COLLECT) {
            int won = G.blind == 2 && G.ante == 8 && !G.endless && !VS.on; plat_sfx(SFX_COINS, 100); next_blind();
            burst(0, 170, 168, 16, SP_TWINKLE, 3, 40);
            if (won) {
                int w = SV.st.deck_won[G.deck_id]; opened_stake = 0; SV.st.wins++;
                if (w <= G.stake) SV.st.deck_won[G.deck_id] = G.stake + 1;
                if (G.stake >= SV.st.stakes && G.stake < STAKES - 1) SV.st.stakes = opened_stake = G.stake + 1;
                end_run(); go(SC_WIN);
            } else enter_shop();
            sync_view();
        }
        break;
    case SC_SHOP:
        if (id >= ID_ITEM && id < ID_ITEM + 6) { pick = id - ID_ITEM; consel = -1; plat_sfx(SFX_PLACE, 110); }
        if (id >= ID_CONS && id < ID_CONS + MAXCONS) { consel = id - ID_CONS; pick = -1; plat_sfx(SFX_PLACE, 110); }
        if (id == ID_USE) { use_selected_cons(); save_run(1); }
        if (id == ID_SELLC && consel >= 0) { sell_cons(consel); consel = -1; }
        if (id == ID_BUY && pick >= 0) {
            if (pick == 3 || pick == 4) { open_pack(pick - 3); break; }
            const char *e = buy(shop_item(pick)); if (e) refuse(e); else { plat_sfx(SFX_COINS, 110); burst(0, shop_x(pick) + 17, 26, 12, SP_TWINKLE, 3, 34); pick = -1; sync_view(); }
        }
        if (id == ID_REROLL) { shop_reroll(); since = 0; pick = -1; plat_sfx(SFX_DICE, 100); }
        if (id == ID_LEAVE) { shop_leave(); enter_blind(); tell(); }
        break;
    case SC_PACK:
        if (id >= ID_ITEM && id < ID_ITEM + 3) { pick = id - ID_ITEM; plat_sfx(SFX_PLACE, 110); }
        if (id == ID_SKIP) { pack_skip(); go(SC_SHOP); }
        if (id == ID_TAKE && pick >= 0) {
            Offer *o = &pack_offer[pick];
            if (pack_id == PK_MOON) { // moons are used on the spot
                uint8_t keep = G.cons[0]; int n = G.cons_n; G.cons[0] = o->id; G.cons_n = 1; use_cons(0, 0, 0); G.cons[0] = keep; G.cons_n = n;
                char b[48]; snprintf(b, 48, "%s is now level %d", HAND[o->id].name, G.level[o->id]); go(SC_SHOP); say(b);
            } else { const char *e = gain(o); if (e) { refuse(e); break; } go(SC_SHOP); }
            sync_view(); plat_sfx(SFX_FAN, 110);
        }
        break;
    case SC_WIN:
        if (id == ID_ENDLESS) { G.endless = 1; enter_shop(); }
        if (id == ID_QUIT) go(SC_TITLE);
        break;
    case SC_NET: case SC_KEYS: case SC_LOBBY: case SC_VSOVER: vs_input(id, in); break;
    case SC_OVER: if (timer > 0) timer--; if (id == ID_NEW) go(SC_DECK); if (id == ID_QUIT) go(SC_TITLE); break;
    }
}

void game_update(const Input *in)
{
    if ((in->pressed || in->touching || tdown) && !touched && !(drag >= 0 && tmoved && tdown && in->touching)) touched = 1;
    if (VS.on || screen >= SC_NET) vs_tick();
    tick(in);
    // faster speeds repeat the step while cards move or score, never while waiting for the player
    Input same = *in; same.pressed = 0;
    for (int k = (1 << SV.st.speed) - 1; k > 0 && !overlay && ((screen == SC_PLAY && phase != PH_IDLE) || (screen == SC_CASH && timer > 0)); k--) tick(&same);
}

void game_init(uint32_t seed)
{
    gfx_init(); memset(&G, 0, sizeof G); G.disabled = -1;
    memset(&SV, 0, sizeof SV); int got = plat_load(&SV, sizeof SV);
    if (got != sizeof SV || SV.st.magic != MAGIC) { // a save from before the collection had an 888 byte run first; keep its statistics
        enum { OLD_RUN = 888, OLD_STATS = 28 }; Stats old = {0}; memcpy(&old, (char *)&SV + OLD_RUN, OLD_STATS);
        memset(&SV, 0, sizeof SV);
        if (got >= OLD_RUN + OLD_STATS - 4 && got < OLD_RUN + 64 && old.magic == 0x444D4133u) { SV.st = old; if (got < OLD_RUN + OLD_STATS) SV.st.speed = 0; SV.st.stakes = old.wins > 0; }
    }
    SV.st.speed &= 3; touched = 1; SV.st.stakes = SV.st.stakes < 0 ? 0 : SV.st.stakes >= STAKES ? STAKES - 1 : SV.st.stakes; stake_choice = 0;
    frame = seed >> 8 & 0xFFFF; vs_load(); if (!me.opt[O_LIVES]) { me.opt[O_LIVES] = 4; me.opt[O_FROM] = 2; }
    has_run = SV.run.magic == MAGIC && SV.run.sum == checksum(&SV.run);
    SV.st.magic = MAGIC; if (!has_run) SV.run.rng = seed;
    frame = seed & 0xFFFF; go(SC_TITLE); tdown = 0;
}

// ------------------------------------------------------------------ drawing
static void panel(FB f, int x, int y, int w, int h, uint16_t c) { p_panel(f, x, y, w, h, c); }
static void ctext(FB f, int x, int y, const char *s, uint16_t c) { g_text_center(f, x, y, s, c, INK, 1); }

static void picked(FB f, int x, int y, int w, int h) { uint16_t c = aframe & 16 ? RGB(31, 29, 18) : GOLD; g_rrect_outline(f, x - 1, y - 1, w + 2, h + 2, 5, c); g_rrect_outline(f, x - 2, y - 2, w + 4, h + 4, 6, INK); }
static const uint16_t RARE_COL[] = {RGB(12, 19, 26), RGB(10, 24, 14), RGB(29, 11, 14), RGB(31, 25, 6)};
static const uint16_t *trinket_pic(const Trinket *t, int off) { int q = TRINKET[t->id].rarity; return frame_pic(t->id | t->ed << 8 | 1 << 14, icon(IC_TRINKET, t->id), q, t->ed, off); }
static void draw_trinket(FB f, int x, int y, const Trinket *t, int off) { g_img(f, trinket_pic(t, off), FW, FH, x, y); }
static const uint16_t *cons_img(int id) { return id < NHANDS ? icon(IC_MOON, id) : icon(IC_ITEM, SPELL[id - NHANDS].spr); }
// middle, angle and size, so that offers can swing in
static void draw_offer(FB f, int cx, int cy, const Offer *o, int ang, int sx, int sy)
{
    static const uint8_t ps[] = {SPR_I_PK_CARD, SPR_I_PK_MOON, SPR_I_PK_SPELL, SPR_I_PK_TRINK}; Trinket t = {o->id, o->ed, 0, 0, 0}; const uint16_t *p = 0;
    switch (o->kind) {
    case OF_TRINKET: p = trinket_pic(&t, 0); break;
    case OF_CONS: p = frame_pic(o->id | 2 << 14, cons_img(o->id), 4, 5, 0); break;
    case OF_CARD: card_at(f, cx, cy, &o->card, 0, ang, sx, sy); return;
    case OF_PACK: p = frame_pic(o->id | 3 << 14, icon(IC_ITEM, ps[o->id]), 5, 6, 0); break;
    case OF_RELIC: p = frame_pic(4 << 14, icon(IC_ITEM, SPR_I_RELIC), 6, 7, 0); break;
    }
    if (p) g_spin(f, p, FW, FH, cx, cy, ang, sx, sy);
}
static void show_offer(FB f, int x, int y, const Offer *o, int k, int chosen) // drops in turning, one after the other
{
    int t = since - k * 4, d = ease(t, 16), flip = t < 14 ? icos(t < 0 ? 512 : 512 - t * 512 / 14) : 256; if (t < 0) return; if (flip < 0) flip = -flip;
    draw_offer(f, x + 17, y + 21 - d * 60 / 256 - (chosen ? 2 : 0) + (t > 40 && !chosen ? bob(k) : 0), o, d * (k & 1 ? 60 : -60) / 256, chosen ? 268 : flip < 16 ? 16 : flip, chosen ? 268 : 256);
}
static void card_text(const Card *c, char *name, char *desc)
{
    if (face_down(c)) { strcpy(name, "A hidden face card"); desc[0] = 0; return; }
    if (c->enh == ENH_STONE) strcpy(name, "A slab of stone"); else sprintf(name, "%s of %s", RANK_NAME[c->rank], SUIT_NAME[c->suit]);
    int n = 0; desc[0] = 0;
    if (c->enh) n = sprintf(desc, "%s: %s", ENH_NAME[c->enh], ENH_DESC[c->enh]);
    if (c->bonus) sprintf(desc + n, "%s+%d Chips learned", n ? ", " : "", c->bonus);
}
static void offer_text(const Offer *o, char *name, char *desc)
{
    Trinket t = {o->id, o->ed, 0, 0, o->kind == OF_TRINKET ? trinket_start(o->id) : 0};
    switch (o->kind) {
    case OF_TRINKET: strcpy(name, TRINKET[o->id].name); trinket_desc(&t, desc, 200); break;
    case OF_CONS: strcpy(name, cons_name(o->id)); cons_desc(o->id, desc, 200); break;
    case OF_CARD: card_text(&o->card, name, desc); if (!desc[0]) strcpy(desc, "Adds this card to your deck"); break;
    case OF_PACK: strcpy(name, PACK[o->id][0]); strcpy(desc, PACK[o->id][1]); break;
    case OF_RELIC: sprintf(name, "Relic: %s", RELIC[o->id][0]); strcpy(desc, RELIC[o->id][1]); break;
    default: name[0] = desc[0] = 0;
    }
}
static void info(FB f, int x, int y, int w, int h, const char *name, const char *desc, uint16_t nc)
{
    panel(f, x, y, w, h, PANEL); t_draw(f, F12, x + 7, y + 5, name, nc);
    g_text_wrap(f, x + 7, y + 17, w - 12, desc, WHITE, 0, 9);
}
static void rarity_tag(FB f, int right, int y, int id)
{
    const char *s = RARITY[TRINKET[id].rarity]; g_text_shadow(f, right - g_textw(s, 1), y, s, blend(RARE_COL[TRINKET[id].rarity], WHITE, 6), INK, 1);
}
static void draw_buttons(FB f, int part) // part: 0 all, while playing 1 those that stay, 2 those between the hand cards and the pouch
{
    build();
    for (int i = 0; i < B_n; i++) {
        Btn *b = &B[i]; int mid = b->y >= HANDS_Y0 && b->y < HANDS_Y1 - 2; if (part && part != 1 + mid) continue; int foc = use_keys && focus == b->id && !(screen == SC_PLAY && !overlay);
        if (b->style == ST_BTN) {
            int down = tdown && b->en && tlast_x >= b->x && tlast_x < b->x + b->w && tlast_y >= b->y && tlast_y < b->y + b->h, big = b->h > 21 && t_width(F12, b->s) < b->w - 6; uint16_t tc = b->en ? RGB(31, 30, 26) : RGB(17, 16, 18);
            p_button(f, b->x, b->y, b->w, b->h, b->c, down, b->en);
            if (big) t_center(f, F12, b->x + b->w / 2, b->y + down * 2 + (b->h - 11) / 2, b->s, tc); else ctext(f, b->x + b->w / 2, b->y + down * 2 + (b->h - 7) / 2, b->s, tc);
        }
        if (foc) g_rrect_outline(f, b->x - 2, b->y - 2, b->w + 4, b->h + 4, 5, aframe & 16 ? WHITE : GOLD);
    }
}
static void draw_pops(FB f, int top)
{
    for (int i = 0; i < 10; i++) if (pops[i].t && pops[i].top == top) {
        int big = pops[i].t > 34 ? 2 : 1, w = g_textw(pops[i].s, big), x = pops[i].x - w / 2; if (x + w > 254) x = 254 - w; if (x < 2) x = 2;
        g_text_outline(f, x, pops[i].y, pops[i].s, pops[i].c, INK, big);
    }
}
static void draw_note(FB f, int y)
{
    if (!note_t) return;
    int w = g_textw(note, 1) + 16;
    if (w > 250) { panel(f, 38, y, 180, 28, RGB(17, 4, 6)); g_text_wrap(f, 46, y + 5, 166, note, WHITE, INK, 10); return; }
    panel(f, 128 - w / 2, y, w, 18, RGB(17, 4, 6)); ctext(f, 128, y + 6, note, WHITE);
}

static void hud(FB f) // painted through g_clip, one plate at a time
{
    char b[40], n[24]; int play = screen == SC_PLAY, spr = foe_spr(), slam = play && phase == PH_COUNT && timer > 36 ? (timer - 36) / 2 : 0;
    panel(f, 3, 3, 72, 58, PANEL); g_rrect(f, 6, 6, 66, 14, 2, INK); g_vgrad(f, 7, 7, 64, 12, G.blind == 2 ? RGB(29, 6, 8) : G.blind ? RGB(29, 16, 5) : RGB(9, 17, 28), G.blind == 2 ? RGB(13, 1, 4) : G.blind ? RGB(14, 6, 2) : RGB(3, 6, 14));
    t_fit(f, F12, 39, 13, 64, duel() ? his_name() : BOSS[spr].name, WHITE);
    ctext(f, 39, 23, duel() ? "Beat" : "Goal", DIM); if (duel()) { double s = 0; int h; if (play) his_duel(&s, &h); fmt_num(s, n); } else fmt_num(play ? G.goal : blind_goal(G.ante, G.blind), n);
    t_fit(f, F20, 39, 38, 64, n, RGB(31, 12, 9)); { char r[8]; int k = blind_reward(G.blind); for (int i = 0; i < k; i++) r[i] = '$'; r[k] = 0; ctext(f, 39, 50, r, GOLD); }
    panel(f, 3, 63, 72, 34, PANEL); ctext(f, 39, 67, "Score", DIM); fmt_num(play ? vscore : 0, n); t_fit(f, F20, 39, 84, 64, n, play && phase == PH_COUNT && timer > 10 ? RGB(31, 27, 12) : WHITE);
    panel(f, 3, 99, 72, 46, PANEL);
    int t = vtype, dark = 0; double c = vchips, m = vmult;
    if (play && phase <= PH_IDLE && sel_mask) { int s[MAXHAND], k = sel_list(s), mask; Card cc[5]; for (int i = 0; i < k; i++) { cc[i] = G.deck[G.hand[s[i]]]; dark |= face_down(&cc[i]); } t = eval_hand(cc, k, &mask); hand_value(t, &c, &m); }
    if (!play || dark) t = -1; // a hidden card in the selection hides the hand too
    if (fire_left) fire_draw(f, 5, 119);
    if (play && dark) t_center(f, F12, 39, 104, "? ? ?", WHITE);
    if (t >= 0) t_fit(f, F12, 39, 108, 66, HAND[t].name, WHITE);
    for (int i = 0; i < 2; i++) { int x = i ? 42 - slam : 6 + slam; g_rrect(f, x, 117, 30, 17, 3, INK); g_vgrad(f, x + 1, 118, 28, 15, i ? RGB(31, 9, 9) : RGB(10, 18, 31), i ? RGB(15, 1, 4) : RGB(3, 7, 17)); g_fill(f, x + 2, 118, 26, 1, i ? RGB(31, 20, 19) : RGB(20, 26, 31)); }
    if (!slam) ctext(f, 40, 122, "x", WHITE);
    fmt_num(t >= 0 ? c : 0, n); t_fit(f, F12, 21 + slam, 126, 27, n, WHITE); fmt_num(t >= 0 ? m : 0, n); t_fit(f, F12, 57 - slam, 126, 27, n, WHITE);
    if (t >= 0) { sprintf(b, "level %d", G.level[t]); ctext(f, 39, 136, b, G.level[t] > 1 ? GOLD : DIM); }
    panel(f, 3, 147, 72, 42, PANEL);
    sprintf(b, "$%d", vmoney); t_fit(f, F20, 39, 159, 64, b, GOLD);
    sprintf(b, "Ante %d%s", G.ante, G.endless ? "" : "/8"); ctext(f, 39, 169, b, WHITE);
    if (VS.on) { int m = me.opt[O_LIVES]; hearts(f, 39 - (m > 5 ? 5 : m) * 4, m > 5 ? 176 : 178, me.lives, m > 5 ? 5 : m); if (m > 5) hearts(f, 39 - (m - 5) * 4, 182, me.lives - 5, m - 5); return; }
    sprintf(b, "Round %d", (G.ante - 1) * 3 + G.blind + 1); ctext(f, 39, 178, b, DIM);
}
static void trinket_row(FB f)
{
    for (int k = 0; k < 2; k++) for (int i = 0; i < vtr_n; i++) { // the one that is working comes last, on top
        int p = hop(tr_pop[i]), off = i == vdisabled && screen == SC_PLAY, x = tr_x(i, vtr_n, 78, 175); if ((!tr_pop[i]) == k) continue;
        if (!k) g_img(f, trinket_pic(&vtr[i], off), FW, FH, x, 4 + bob(i)); else g_spin(f, trinket_pic(&vtr[i], off), FW, FH, x + 17, 27 + p, (tr_pop[i] & 2 ? 1 : -1) * p * 7, 256 + p * 16, 256 + p * 16); }
    char b[16]; sprintf(b, "%d/%d", vtr_n, max_trinkets()); int w = g_textw(b, 1); if (screen != SC_PLAY || phase <= PH_IDLE) g_text_outline(f, 251 - w, 48, b, DIM, INK, 1);
}
static void logo(FB f, int y) { int t = enter_top, d = 256 - spring(t - 6, 26); g_img(f, logo_pic(), 252, 58, 2, y - d * 70 / 256 + wave(2, 0, 2)); }

static void draw_speech(FB f) // the words appear on the table one letter after the other
{
    char a[48], *b; snprintf(a, speech.n + 1, "%s", speech.s); int over = screen == SC_OVER, x = over ? FOE_X + 12 : FOE_X, y = 152, w = over ? 148 : 172, lim = 0, l = strlen(speech.s); if (t_width(F12, speech.s) > w) { for (int i = 0; i < l; i++) { if (speech.s[i] == ' ') { char c = speech.s[i]; speech.s[i] = 0; if (t_width(F12, speech.s) <= w) lim = i; speech.s[i] = c; } } }
    if (lim) { speech.s[lim] = 0; int x0 = x - t_width(F12, speech.s) / 2, x1 = x - t_width(F12, speech.s + lim + 1) / 2; speech.s[lim] = ' '; b = speech.n > lim ? a + lim + 1 : a + strlen(a); if (speech.n > lim) a[lim] = 0; t_draw(f, F12, x0, y, a, RGB(31, 27, 19)); t_draw(f, F12, x1, y + 15, b, RGB(31, 27, 19)); }
    else t_draw(f, F12, x - t_width(F12, speech.s) / 2, y + 6, a, RGB(31, 27, 19));
}
static void render_top(FB f)
{
    char b[64], n[24]; if (screen >= SC_NET) { vs_top(f); draw_pops(f, 1); return; }
    if (screen == SC_TITLE || screen == SC_DECK || screen == SC_HELP || screen == SC_FOUND) {
        logo(f, 1); sprintf(b, "Wins %d   Best ante %d   Trinkets %d/%d", SV.st.wins, SV.st.best_ante, seen_count(), SPR_T_COUNT); g_text_outline(f, 128 - g_textw(b, 1) / 2, 171, b, RGB(29, 27, 23), INK, 1);
        fmt_num(SV.st.best, n); snprintf(b, 64, "Best hand %s", n); g_text_outline(f, 128 - g_textw(b, 1) / 2, 181, b, GOLD, INK, 1); return;
    }
    if (screen == SC_OVER || screen == SC_WIN) {
        int win = screen == SC_WIN, w; const char *s = win ? "You Cheated Death" : "You Are Dead"; w = g_textw(s, 2);
        g_text_outline(f, 128 - w / 2, 12 - (256 - spring(since - 4, 30)) * 40 / 256, s, win ? GOLD : RGB(31, 8, 9), INK, 2);
        int spr = win ? SPR_B_REAPER : foe_spr();
        if (win) { int br = wave(6, 0, 6); g_spin(f, big_face(spr), 64, 64, 64, 104 - br / 4 - ease(since, 24) / 4, 0, 384 - br, 384 + br); } else if (speech.t) draw_speech(f); int px = ease(since - 8, 18) * 140 / 256; if (px) return; int X = win ? 131 : 10, W = win ? 112 : 78; panel(f, X - 7, 48, W + 14, 116, PANEL);
        if (win) strcpy(b, "Beat all 8 antes"); else sprintf(b, "Killed by %s", BOSS[spr].name);
        g_text_wrap(f, X, 55, W, b, WHITE, INK, 10);
        sprintf(b, "Reached ante %d", G.ante - win); g_text(f, X, 82, b, DIM, 1);
        g_text(f, X, 98, "Best hand", DIM, 1); fmt_num(G.best, n); t_draw(f, t_width(F20, n) < W ? F20 : F12, X, 108, n, GOLD); g_text(f, X, 128, HAND[G.best_type].name, WHITE, 1);
        if (!win) { fmt_num(G.goal - G.score, n); snprintf(b, 64, "Short by"); g_text(f, X, 141, b, RGB(31, 14, 12), 1); g_text(f, X, 151, n, RGB(31, 14, 12), 1); } return;
    }
    trinket_row(f);
    if (screen == SC_PLAY) {
        if (act.slam > 34 && G.blind == 2) t_center(f, F20, FOE_X, 158, duel() ? his_name() : BOSS[G.boss].name, RGB(31, 9, 8));
        int talking = speech.t && (phase <= PH_IDLE || phase == PH_AFTER || phase == PH_WAIT); foe_bar(f);
        for (int k = 0; k < 2; k++) for (int i = 0; i < pc_n; i++) if ((!card_pop[i]) != k && !(pc_break >> i & 1 && !card_pop[i])) card_at(f, pcp[i].x / 8, pcp[i].y / 8, &pc[i], debuffed(&pc[i]), pcp[i].ang, pcp[i].sc, pcp[i].sc);
        for (int i = 0; i < 16; i++) if (fly[i].on && fly[i].top) card_at(f, fly[i].x / 8 + CW / 2, fly[i].y / 8 + CH / 2, &fly[i].c, 0, fly[i].ang, 256, 256);
        if (phase == PH_WON) { static const char *const VT[] = {"Defeated!", "Blind Lost", "Duel Won!", "Duel Lost", "A Draw"}; const char *s = saved_soul ? "Saved by the Lost Soul" : VS.on ? VT[VS.result] : "Defeated!"; int k = 2, w = g_textw(s, k), bad = VS.on && (VS.result == VR_FAILED || VS.result == VR_DUEL_LOST); g_text_outline(f, 164 - w / 2, 118 - (256 - spring(86 - timer, 22)) * 30 / 256, s, bad ? RGB(31, 8, 9) : GOLD, INK, k);
            if (VS.on && VS.result == VR_DUEL_LOST) ctext(f, 164, 138, "You lose a life", WHITE); if (VS.on && VS.result == VR_DUEL_WON) ctext(f, 164, 138, "Your rival loses a life", WHITE); if (VS.on && VS.result == VR_FAILED) ctext(f, 164, 138, me.opt[O_FAIL] ? "It costs you a life" : "No reward, but you live", WHITE); if (duel()) rival_box(f, 143); }
        else if (phase == PH_COUNT) { fmt_num(ev_score, n); int w = g_textw(n, 2); if (w > 170) ctext(f, 164, 122, n, WHITE); else g_text_outline(f, 164 - w / 2, 114 - (256 - spring(45 - timer, 16)) * 12 / 256, n, ev_score >= foe_total() ? GOLD : WHITE, INK, 2); }
        else if (duel()) { if (phase == PH_WAIT) { ctext(f, 164, 120, "All hands played.", WHITE); ctext(f, 164, 131, "Now it's up to your rival...", GOLD); } if (talking) draw_speech(f); else if (phase <= PH_IDLE || phase >= PH_AFTER) rival_box(f, 143); }
        else if (talking) draw_speech(f);
        else if (VS.on && G.blind < 2 && phase <= PH_IDLE) rival_strip(f, 166);
        else if (G.blind == 2 && phase <= PH_IDLE && !act.slam) info(f, 82, 144, 168, 38, BOSS[G.boss].name, curse_off() ? "The curse is lifted" : BOSS[G.boss].desc, RGB(31, 14, 12));
    } else {
        char nm[40] = "", ds[200] = ""; const char *big = "Cash Out"; int foe = screen == SC_BLIND && !VS.on; const int talking = 0; (void)talking;
        if (screen == SC_BLIND) { big = VS.on ? duel() ? "Duel!" : "On Your Own" : ""; snprintf(nm, 40, "Boss: %s", BOSS[G.boss].name); strcpy(ds, curse_off() ? "The curse is lifted" : BOSS[G.boss].desc);
            if (VS.on && VS.lap >= VS.from) { snprintf(nm, 40, "Boss: %s", his_name()); strcpy(ds, "Same deal for both. The lower score loses a life."); } }
        if (screen == SC_SHOP) { big = "Grave Goods"; if (consel >= 0 && consel < G.cons_n) { strcpy(nm, cons_name(G.cons[consel])); cons_desc(G.cons[consel], ds, 200); } }
        if (screen == SC_PACK) big = PACK[pack_id][0];
        int w = g_textw(big, 2); g_text_outline(f, 164 - w / 2, (VS.on ? 81 : 72) + bob(0) - (256 - spring(since, 24)) * 40 / 256, big, GOLD, INK, 2); if (VS.on) rival_strip(f, 61);
        if (nm[0]) info(f, 82, foe ? 112 : 102, 168, screen == SC_BLIND ? 38 : 47, nm, ds, RGB(31, 20, 12));
        if (screen == SC_BLIND && duel()) rival_box(f, 144);
        if (screen == SC_BLIND && G.blind < 2) { loot_text(G.blind, ds, 200); info(f, 82, foe ? 151 : 145, 168, 38, G.loot_x2 ? "Loot for skipping, doubled" : "Loot for skipping", ds, GOLD); }
        if (screen == SC_SHOP) { // owned relics
            int k = 0; for (int i = 0; i < REL_COUNT; i++) if (G.relics >> i & 1) { if (k < 6) { snprintf(b, 64, "- %s", RELIC[i][0]); g_text_outline(f, 84 + k % 2 * 86, 154 + k / 2 * 12, b, RGB(27, 20, 31), INK, 1); } k++; }
        }
    }
    draw_pops(f, 1);
}

static void draw_cons(FB f, int y)
{
    for (int i = 0; i < max_cons() || i < G.cons_n; i++) {
        int x = cons_x(i); p_window(f, x, y, 34, 34, i == consel ? RGB(17, 10, 22) : RGB(7, 5, 10), i == consel ? RGB(9, 4, 14) : RGB(3, 2, 5)); if (i == consel) picked(f, x + 1, y + 1, 32, 32);
        if (i < G.cons_n) g_img(f, cons_img(G.cons[i]), 32, 32, x + 1, y + 1 + (i == consel ? wave(12, 0, 2) : 0));
    }
}
static void render_overlay(FB f)
{
    char b[64], d[200], n[24];
    if (overlay == OV_TRINKETS) {
        t_center(f, F12, 128, 5, "Your trinkets", RGB(31, 27, 18));
        for (int k = 0; k <= G.tr_n; k++) { int i = k == G.tr_n ? pick : k; if (i < 0 || i >= G.tr_n || (k < G.tr_n && i == pick)) continue; // the chosen one on top
            int x = tr_x(i, G.tr_n, 5, 246); draw_trinket(f, x, 22 - (i == pick ? 3 : 0), &G.tr[i], 0); if (i == pick) picked(f, x, 19, FW, FH); }
        if (pick >= 0 && pick < G.tr_n) { trinket_desc(&G.tr[pick], d, 200); info(f, 5, 72, 246, 46, TRINKET[G.tr[pick].id].name, d, GOLD); rarity_tag(f, 244, 77, G.tr[pick].id); }
        else info(f, 5, 72, 246, 46, G.tr_n ? "Tap a trinket" : "No trinkets yet", G.tr_n ? "They trigger from left to right, so put +Mult before X Mult." : "Buy some in the shop between rounds.", GOLD);
    } else if (overlay == OV_PILE) {
        int left[4][15] = {{0}}, all[4][15] = {{0}}, inplay = screen == SC_PLAY;
        for (int i = 0; i < G.deck_n; i++) if (G.deck[i].rank && G.deck[i].enh != ENH_STONE) all[G.deck[i].suit][G.deck[i].rank]++;
        for (int i = 0; i < G.draw_n && inplay; i++) { Card c = G.deck[G.draw[i]]; left[c.suit][c.rank] += c.enh != ENH_STONE; }
        sprintf(b, inplay ? "%d cards left to draw" : "%d cards in your deck", inplay ? G.draw_n : G.deck_n); t_center(f, F12, 128, 5, b, RGB(31, 27, 18));
        panel(f, 4, 20, 248, 100, PANEL); static const char *const R1[] = {"", "", "2", "3", "4", "5", "6", "7", "8", "9", "10", "J", "Q", "K", "A"};
        static const uint16_t sc[] = {RGB(18, 17, 27), RGB(29, 9, 11), RGB(6, 20, 17), RGB(30, 17, 5)};
        for (int r = 2; r < 15; r++) ctext(f, 42 + (r - 2) * 16, 25, R1[r], DIM);
        for (int s = 0; s < 4; s++) { g_rrect(f, 9, 38 + s * 20, 22, 15, 3, sc[s]); char q[2] = {SUIT_NAME[s][0], 0}; ctext(f, 20, 42 + s * 20, q, WHITE);
            for (int r = 2; r < 15; r++) { int k = inplay ? left[s][r] : all[s][r]; sprintf(b, "%d", k); ctext(f, 42 + (r - 2) * 16, 42 + s * 20, b, k > 1 ? GOLD : k ? WHITE : RGB(9, 9, 13)); } }
        int e[ENH_COUNT] = {0}, x = 8; for (int i = 0; i < G.deck_n; i++) if (G.deck[i].rank) e[G.deck[i].enh]++;
        for (int i = 1, k = 0; i < ENH_COUNT; i++) if (e[i]) { sprintf(b, "%s %d", ENH_NAME[i], e[i]); g_text_outline(f, x + k % 3 * 84, 128 + k / 3 * 12, b, WHITE, INK, 1); k++; }
    } else if (overlay == OV_HANDS) {
        panel(f, 4, 3, 248, 156, PANEL);
        for (int i = 0; i < NHANDS; i++) { int y = 7 + (NHANDS - 1 - i) * 12.6; double c, m; hand_value(i, &c, &m);
            g_text(f, 10, y, HAND[i].name, G.played[i] ? WHITE : DIM, 1); sprintf(b, "lv %d", G.level[i]); g_text(f, 112, y, b, G.level[i] > 1 ? GOLD : DIM, 1);
            fmt_num(c, n); sprintf(b, "%s x %d", n, (int)m); g_text(f, 150, y, b, RGB(18, 25, 31), 1); sprintf(b, "%d", G.played[i]); g_text(f, 230, y, b, DIM, 1); }
    } else { int w = g_textw("Paused", 2); g_text_outline(f, 128 - w / 2, 32, "Paused", RGB(31, 27, 18), INK, 2); }
    draw_buttons(f, 0); if (overlay == OV_TRINKETS) draw_note(f, 1);
}

static const uint16_t STAKE_COL[STAKES] = {RGB(20, 13, 7), RGB(20, 21, 23), RGB(27, 5, 6), RGB(8, 8, 11), RGB(31, 25, 6)};
// the collection has no run to look at, so counters and wishes are left out
static void collection_text(const Trinket *t, char *o)
{
    const char *d = TRINKET[t->id].desc, *cut = strstr(d, " (now"); if (!cut) cut = strstr(d, " (#");
    for (; *d && d != cut; d++) if (*d == '#') o += sprintf(o, t->id == SPR_T_FLARE ? "1" : t->id == SPR_T_LIST ? "chosen hand type" : t->id == SPR_T_KEEP || t->id == SPR_T_TOTEM ? "cards of one suit" : "chosen card"); else *o++ = *d;
    *o = 0;
}
static void play_still(FB f) // above and below the hand cards
{
    char b[16];
        draw_cons(f, 3);
        for (int i = G.draw_n > 30 ? 3 : G.draw_n > 12 ? 2 : G.draw_n > 0; i-- > 0; ) g_img(f, &art_backs[BACK[G.deck_id] * CW * CH], CW, CH, 219 + i, 1 + i);
        sprintf(b, "%d", G.draw_n); { int w = g_textw(b, 1); g_text_outline(f, 215 - w, 8, b, WHITE, INK, 1); }
    draw_buttons(f, 1);
}
static void play_moving(FB f) // the cards and everything that comes and goes
{
    char b[128], nm[40], ds[200];
        if (consel >= 0 && consel < G.cons_n) { cons_desc(G.cons[consel], ds, 200); info(f, 4, 41, 248, 39, cons_name(G.cons[consel]), "", GOLD); g_text_wrap(f, 11, 58, 190, ds, WHITE, 0, 9); }
        else if (__builtin_popcount(sel_mask) == 1 && phase == PH_IDLE) { // card tooltip
            Card c = G.deck[G.hand[__builtin_ctz(sel_mask)]]; card_text(&c, nm, ds); snprintf(b, sizeof b, "%s%s", nm, debuffed(&c) ? " (cursed)" : ""); int up = ds[0] ? 6 : 0;
            t_center(f, F12, 128, 60 - up * 2, b, ds[0] ? GOLD : RGB(31, 29, 23)); if (up) g_text_outline(f, 128 - g_textw(ds, 1) / 2, 63, ds, WHITE, INK, 1); }
        for (int k = 0; k <= G.hand_n; k++) { int i = k == G.hand_n ? drag : k; if (i < 0 || i >= G.hand_n || (k < G.hand_n && i == drag)) continue; // dragged card last
            int d = G.hand[i], p = hop(held_pop[i]), x = cx[d] / 8 + CW / 2, y = cy[d] / 8 + CH / 2 + (phase == PH_IDLE ? bob(i) : 0) - p * 2, z = cs[d] + p * 10, a = ca[d] / 16 + (held_pop[i] & 2 ? p * 4 : -p * 4), turn = cflip[d] ? icos(cflip[d] * 512 / 14) : 256; Card c = G.deck[d];
            if (sel_mask >> i & 1) g_spin(f, halo_pic(), CW + 6, CH + 6, x, y, a, z, z);
            if (turn < 0) g_spin(f, art_backs + BACK[G.deck_id] * CW * CH, CW, CH, x, y, a, z * -turn >> 8, z); else card_at(f, x, y, &c, debuffed(&c), a, z * turn >> 8, z);
            if (use_keys && i == cursor && consel < 0) { int q0 = y - 37 + ((aframe >> 4) & 1); for (int q = 0; q < 6; q++) { g_fill(f, x - 6 + q, q0 + q, 12 - 2 * q, 1, INK); if (q < 4) g_fill(f, x - 4 + q, q0 + q, 8 - 2 * q, 1, GOLD); } } }
    draw_buttons(f, 2); for (int i = 0; i < 16; i++) if (fly[i].on && !fly[i].top) card_at(f, fly[i].x / 8 + CW / 2, fly[i].y / 8 + CH / 2, &fly[i].c, 0, fly[i].ang, 256, 256);
    draw_pops(f, 0); draw_note(f, 58);
}
static void render_bottom(FB f)
{
    char b[128], nm[40], ds[200], n[24];
    if (overlay) { render_overlay(f); return; }
    if (screen >= SC_NET) { build(); vs_bottom(f); draw_buttons(f, 0); draw_note(f, screen == SC_KEYS ? 14 : 86); return; }
    switch (screen) {
    case SC_TITLE: break;
    case SC_DECK:
        panel(f, 54, 3, 148, 99, PANEL);
        for (int i = 3; i >= 0; i--) g_spin(f, &art_backs[BACK[deck_choice] * CW * CH], CW, CH, 128 + i * 2 + ease(since - i * 3, 14) / 5, 32 + i, i * 9 + wave(3, i, 5), 256, 256);
        if (SV.st.deck_won[deck_choice]) { int k = SV.st.deck_won[deck_choice] - 1; g_text_shadow(f, 169, 18, "Won", GOLD, INK, 1); g_circle(f, 177, 35, 5, INK); g_circle(f, 177, 34, 4, STAKE_COL[k < STAKES ? k : 0]); }
        t_center(f, F12, 128, 62, DECKS[deck_choice][0], GOLD);
        if (g_textw(DECKS[deck_choice][1], 1) < 138) ctext(f, 128, 82, DECKS[deck_choice][1], WHITE); else g_text_wrap(f, 61, 75, 136, DECKS[deck_choice][1], WHITE, 0, 9);
        panel(f, 54, 105, 148, 31, PANEL); g_circle(f, 65, 115, 5, INK); g_circle(f, 65, 114, 4, STAKE_COL[stake_choice]); t_center(f, F12, 128, 109, STAKE[stake_choice][0], GOLD); ctext(f, 128, 123, STAKE[stake_choice][1], WHITE); break;
    case SC_FOUND:
        for (int i = 0; i < PAGE && col_page * PAGE + i < SPR_T_COUNT; i++) {
            int id = col_page * PAGE + i, x = 6 + i % 7 * 35, y = 3 + i / 7 * 35, on = id == pick;
            p_window(f, x, y, 34, 34, on ? RGB(17, 10, 20) : seen(id) ? blend(RGB(4, 3, 6), RARE_COL[TRINKET[id].rarity], 13) : RGB(5, 4, 7), seen(id) ? blend(RGB(3, 2, 4), RARE_COL[TRINKET[id].rarity], 4) : RGB(3, 2, 4));
            if (seen(id)) g_img(f, icon(IC_TRINKET, id), 32, 32, x + 1, y + 1); else g_img_tint(f, icon(IC_TRINKET, id), 32, 32, x + 1, y + 1, RGB(11, 11, 15), 32);
            if (on) picked(f, x + 1, y + 1, 32, 32);
        }
        if (pick >= 0) {
            Trinket t = {pick, 0, 0, 0, trinket_start(pick)}; int ok = seen(pick); ds[0] = 0;
            if (ok) collection_text(&t, ds);
            info(f, 5, 111, 246, 48, ok ? TRINKET[pick].name : "???", ok ? ds : "You have not held this one yet", ok ? GOLD : DIM); rarity_tag(f, 244, 116, pick);
        } else { panel(f, 5, 111, 246, 48, PANEL); sprintf(b, "Page %d of %d", col_page + 1, (SPR_T_COUNT + PAGE - 1) / PAGE); ctext(f, 128, 122, b, WHITE); sprintf(b, "%d of %d trinkets found", seen_count(), SPR_T_COUNT); ctext(f, 128, 137, b, GOLD); }
        break;
    case SC_HELP:
        panel(f, 4, 4, 248, 156, PANEL);
        g_text_wrap(f, 12, 11, 234, "Select up to 5 cards and play a poker hand. Your score is Chips x Mult. Reach the goal before you run out of hands: they are the candles on the table.\n"
            "Discard to swap cards for new ones. Beat 3 opponents per ante; the third is a boss with a nasty rule. Beat DEATH in ante 8 to win.\n"
            "Spend money on trinkets, spells, moons and packs. $5 saved earns $1 each round, up to $5. Trinkets trigger from left to right.\n"
            "Buttons: A select, X play, Y discard, L and R sort, B clear, Up for spells, Select trinkets, Start pause.", WHITE, 0, 10); break;
    case SC_BLIND:
        for (int i = 0; i < 3; i++) {
            int x = 5 + i * 82, cur = i == G.blind, riv = i == 2 && VS.on && VS.lap >= VS.from, spr = i == 0 ? SPR_B_SKEL : i == 1 ? SPR_B_WIGHT : riv ? FACES[him.face % NFACES] : G.boss, y = (cur ? 4 : 13) - ease(since - i * 5, 18) * 190 / 256, done = i < G.blind; uint16_t tone = i == 2 ? RGB(18, 3, 6) : i ? RGB(20, 9, 3) : RGB(6, 10, 19);
            panel(f, x, y, 82, cur ? 163 : 120, cur ? RGB(13, 8, 13) : PANEL); if (cur) picked(f, x + 1, y + 1, 80, 161);
            t_fit(f, F12, x + 41, y + 11, 74, riv ? his_name() : BOSS[spr].name, cur ? RGB(31, 28, 20) : DIM);
            p_window(f, x + 6, y + 19, 70, 63, blend(tone, RGB(31, 28, 22), cur ? 9 : 0), done ? RGB(3, 2, 4) : blend(tone, RGB(0, 0, 0), 22));
            if (!done) for (int k = 0; k < 9; k++) { int a = k * 7 - 28, w = 26 - (a * a) / 40; if (w > 0) g_fill(f, x + 41 - w, y + 78 - k % 3, 2 * w, 1, blend(tone, RGB(0, 0, 0), 26)); }
            { const uint16_t *p = big_face(spr); int br = cur ? wave(6, 0, 7) : 0, h = 246 + br; if (done) g_img_tint(f, p, 64, 64, x + 9, y + 17, RGB(4, 3, 5), 25); else g_spin(f, p, 64, 64, x + 41, y + 81 - (32 * h >> 8), 0, 246 - br / 2, h); }
            if (done) { t_center(f, F20, x + 41, y + 44, "Slain", RGB(29, 6, 7)); ctext(f, x + 41, y + 96, "Done", RGB(12, 24, 13)); }
            else if (riv) { t_center(f, F12, x + 41, y + 87, "Duel", RGB(31, 12, 9)); int m = me.opt[O_LIVES] > 9 ? 9 : me.opt[O_LIVES]; hearts(f, x + 41 - m * 4, y + 101, vs.his_lives, m); }
            else { ctext(f, x + 41, y + 85, "Goal", DIM); fmt_num(blind_goal(G.ante, i), n); t_fit(f, F20, x + 41, y + 100, 72, n, RGB(31, 12, 9)); }
            if (!done) { sprintf(b, "Reward $%d", blind_reward(i)); ctext(f, x + 41, y + 110, b, GOLD); }
        } break;
    case SC_PLAY: play_moving(f); return;
    case SC_CASH: {
        panel(f, 38, 4, 180, 146, PANEL); int tot = 0, vis = cash_n - (timer > 20 ? (timer - 20 + 11) / 12 : 0);
        for (int i = 0; i < cash_n; i++) { tot += cashl[i].amount; if (i >= vis) continue; g_text(f, 48, 13 + i * 12, cashl[i].what, WHITE, 1); if (cashl[i].amount) { sprintf(b, "$%d", cashl[i].amount); g_text(f, 206 - g_textw(b, 1), 13 + i * 12, b, GOLD, 1); } }
        g_fill(f, 48, 126, 160, 1, RGB(17, 11, 7)); if (timer <= 20) { sprintf(b, "Total $%d", tot); t_center(f, F20, 128, 131, b, GOLD); } break;
    }
    case SC_SHOP:
        for (int i = 0; i < 6; i++) { Offer *o = shop_item(i); int x = shop_x(i); if (!o->kind) continue;
            if (i == pick) picked(f, x - 1, o->kind == OF_CARD ? 0 : 2, 36, o->kind == OF_CARD ? 48 : 44); show_offer(f, x, 5, o, i, i == pick); if (since < i * 4 + 12) continue;
            sprintf(b, "$%d", offer_cost(o)); p_window(f, x + 3, 49, 28, 13, RGB(13, 8, 5), RGB(6, 3, 3)); ctext(f, x + 17, 52, b, can_pay(offer_cost(o)) ? GOLD : RGB(28, 9, 9)); }
        if (pick >= 0 && shop_item(pick)->kind) { offer_text(shop_item(pick), nm, ds); panel(f, 4, 64, 248, 47, PANEL); t_draw(f, F12, 11, 69, nm, GOLD); g_text_wrap(f, 11, 81, 180, ds, WHITE, 0, 9);
            if (shop_item(pick)->kind == OF_TRINKET) rarity_tag(f, 192, 69, shop_item(pick)->id); }
        else if (consel >= 0 && consel < G.cons_n) { cons_desc(G.cons[consel], ds, 200); panel(f, 4, 64, 248, 47, PANEL); t_draw(f, F12, 11, 69, cons_name(G.cons[consel]), GOLD); g_text_wrap(f, 11, 81, 180, ds, WHITE, 0, 9); }
        else { panel(f, 4, 64, 248, 47, PANEL); ctext(f, 128, 73, "Tap something to take a look", DIM); sprintf(b, "You have $%d", G.money); t_center(f, F20, 128, 86, b, GOLD); }
        draw_cons(f, 114); break;
    case SC_PACK:
        t_center(f, F12, 128, 6, "Pick one", RGB(31, 27, 18));
        for (int i = 0; i < pack_n; i++) { int x = pack_x(i), cd = pack_offer[i].kind == OF_CARD; if (i == pick) picked(f, x - 1, cd ? 21 : 23, 36, cd ? 48 : 44); show_offer(f, x, 26, &pack_offer[i], i * 2, i == pick); }
        if (pick >= 0) { offer_text(&pack_offer[pick], nm, ds); info(f, 14, 82, 228, 50, nm, ds, GOLD); if (pack_offer[pick].kind == OF_TRINKET) rarity_tag(f, 236, 87, pack_offer[pick].id); } break;
    case SC_WIN: t_center(f, F12, 128, 38, "Death folds. The crypt is yours.", RGB(31, 28, 20));
        if (opened_stake) { sprintf(b, "New: %s - %s", STAKE[opened_stake][0], STAKE[opened_stake][1]); ctext(f, 128, 56, b, GOLD); }
        break;
    case SC_OVER: t_center(f, F12, 128, 48, "The house always wins.", RGB(31, 28, 20)); break;
    }
    draw_buttons(f, 0);
    draw_pops(f, 0);
    draw_note(f, screen == SC_DECK ? 138 : screen == SC_SHOP ? 48 : screen == SC_PACK ? 134 : 2);
}

// Everything a screen shows, boiled down to numbers: same number, same picture. The parts that never move (the score panel on the left of the
// top screen, the buttons above and below the hand cards) have their own number, so that usually only the moving part is painted again.
static uint32_t H; static void mix(uint32_t v) { H = (H ^ v) * 16777619u; H ^= H >> 15; }
static void mixd(double d) { union { double d; uint32_t u[2]; } c = {d}; mix(c.u[0]); mix(c.u[1]); }
static void mix_all(const void *p, int n) { const uint8_t *b = p; uint32_t h = H; for (; n > 3; n -= 4, b += 4) { uint32_t v; memcpy(&v, b, 4); h = (h ^ v) * 16777619u; h ^= h >> 13; } while (n--) h = (h ^ *b++) * 16777619u; H = h; }
static void mix_state(void) { H = 2166136261u; mix_all(&G, sizeof G); mix(screen); mix(overlay); mix(phase); mix(SV.st.speed); mix(sel_mask); mix(consel); mix(pick); mix(deck_choice); mix(stake_choice); mix(col_page); mix(has_run); }
static uint32_t hud_key(int k) // goal, score and hand, money
{
    H = 2166136261u; mix(screen); mix(G.blind); mix(VS.on);
    if (k == 0) { mixd(G.goal); mix(G.ante); mix(G.boss); mix(G.stake); mixd(blind_goal(G.ante, G.blind)); mix(blind_reward(G.blind)); }
    if (k == 1) { mix_state(); mix(vtype); mixd(vchips); mixd(vmult); mixd(vscore); if (fire_left) mix(aframe); if (screen == SC_PLAY && phase == PH_COUNT) mix(timer); }
    if (k == 2) { mix(vmoney); mix(G.ante); mix(G.endless); mix(me.lives); }
    return H;
}
static uint32_t top_key(void)
{
    if (screen == SC_PLAY) { H = 2166136261u; mix(screen); mix(phase); mix(G.blind); mix(G.boss); mix(curse_off()); mix(max_trinkets()); mixd(G.goal); mixd(ev_score); mix(G.hands > 0); mix(VS.result); mix_all(vtr, sizeof vtr); mix_all(pc, sizeof pc); }
    else mix_state();
    mix(VS.on); mixd(vscore); mix(aframe >> 2); if (since < 66) mix(since); for (int i = 0; i < 10; i++) if (pops[i].t && pops[i].top) { mix(i); mix(pops[i].t); }
    mix(pc_n); mix(pc_break); mix(vtr_n); mix(vdisabled); mix(saved_soul); if (enter_top < 34) mix(enter_top); mix(foe_hit > 0); mix(foe_die > 0); mix(hp_view); mix(speech.t > 0); mix(act.slam > 34); mix(speech.n); for (int i = 0; i < MAXTR; i++) mix(tr_pop[i]);
    for (int i = 0; i < 5; i++) mix(card_pop[i]);
    for (int i = 0; i < pc_n; i++) mix_all(&pcp[i], sizeof(Pose));
    for (int i = 0; i < 16; i++) if (fly[i].on && fly[i].top) { mix(fly[i].x); mix(fly[i].y); mix(fly[i].ang); }
    if (screen == SC_PLAY && (phase == PH_COUNT || phase == PH_WON)) mix(timer);
    return H;
}
static uint32_t still_key(void) // the bottom screen without what moves by itself
{
    if (screen == SC_PLAY && !overlay) { H = 2166136261u; mix(phase == PH_IDLE); mix(sel_mask != 0); mix(G.hands); mix(G.discards); mix(G.draw_n); mix(G.deck_id); mix(SV.st.speed); mix(G.cons_n); mix(max_cons()); mix(consel); mix_all(G.cons, sizeof G.cons); } else mix_state();
    mix(vs_can_claim()); if (tdown && (tlast_y < HANDS_Y0 || tlast_y >= HANDS_Y1 - 2)) mix(tlast_x << 8 | tlast_y); if (screen != SC_PLAY || overlay || consel >= 0) mix(aframe >> 2); if (screen != SC_PLAY && since < 66) mix(since); if (screen != SC_PLAY) { mix(note_t > 0); mix(timer > 0); mix(cash_n); if (screen == SC_CASH) mix(timer); }
    return H;
}
static uint32_t bottom_key(int *calm) // calm: nothing sticks out of the middle part
{
    *calm = 1; if (screen == SC_PLAY) mix_state(); mix(aframe >> 2); if (tdown) mix(tlast_x << 8 | tlast_y); mix(note_t > 0); if (note_t) mix_all(note, sizeof note); mix(cursor); mix(use_keys); mix(drag); for (int i = 0; i < 10; i++) if (pops[i].t && !pops[i].top) { mix(i); mix(pops[i].t); if (pops[i].y < HANDS_Y0 + 3) *calm = 0; }
    if (screen == SC_PLAY) {
        for (int i = 0; i < G.hand_n; i++) { int d = G.hand[i], y = cy[d] / 8 + CH / 2 - hop(held_pop[i]) * 2, a = ca[d] / 16, r = 24 + (cs[d] > 256 ? 4 : 0) + (a < 0 ? -a : a) / 9 + (held_pop[i] ? 5 : 0); mix(cx[d]); mix(cy[d]); mix(ca[d]); mix(cs[d]); mix(cflip[d]); mix(held_pop[i]); if (y - r - 1 < HANDS_Y0 || y + r + 1 > HANDS_Y1 || (use_keys && y - 38 < HANDS_Y0)) *calm = 0; }
        for (int i = 0; i < 16; i++) if (fly[i].on && !fly[i].top) { mix(fly[i].x); mix(fly[i].y); mix(fly[i].ang); *calm = 0; }
    }
    return H;
}
static void wipe(FB f) { for (int y = g_y0; y < g_y1; y++) memset(f + y * SCR_W + g_x0, 0, (g_x1 - g_x0) * 2); }

int game_render(uint16_t *top, uint16_t *bottom)
{
    static uint32_t kh[3], kt, ks, kb; static int was_calm, was_play; static uint16_t still[(HANDS_Y0 + SCR_H - HANDS_Y1) * SCR_W];
    int drawn = 0, calm, hud_on = screen >= SC_BLIND && screen <= SC_PACK, all = touched > 1; uint32_t k;
    aframe = frame; k = top_key();
    if (hud_on) {
        static const uint8_t Y[] = {0, 63, 146, SCR_H}; for (int i = 0; i < 3; i++) { uint32_t q = hud_key(i); if (q == kh[i] && !all) continue; g_clip(0, 76, Y[i], Y[i + 1]); wipe(top); hud(top); kh[i] = q; drawn |= 1; }
    } else kh[0] = kh[1] = kh[2] = 0;
    if (all || k != kt) { g_clip(hud_on ? 76 : 0, SCR_W, 0, SCR_H); wipe(top); render_top(top); drawn |= 1; } kt = k; // whatever flies around passes behind the score panel
    aframe = frame + 2; // idle animation: the two screens take turns
    if (screen == SC_PLAY && !overlay) {
        uint32_t q = still_key(); k = bottom_key(&calm); int fresh = all || !was_play || q != ks;
        if (fresh || k != kb) {
            if (fresh) { // painted once and kept, the cards may fly over it
                g_clip(0, SCR_W, 0, HANDS_Y0); wipe(bottom); play_still(bottom); g_clip(0, SCR_W, HANDS_Y1, SCR_H); wipe(bottom); play_still(bottom);
                memcpy(still, bottom, HANDS_Y0 * SCR_W * 2); memcpy(still + HANDS_Y0 * SCR_W, bottom + HANDS_Y1 * SCR_W, (SCR_H - HANDS_Y1) * SCR_W * 2);
            } else if (!calm || !was_calm) { memcpy(bottom, still, HANDS_Y0 * SCR_W * 2); memcpy(bottom + HANDS_Y1 * SCR_W, still + HANDS_Y0 * SCR_W, (SCR_H - HANDS_Y1) * SCR_W * 2); }
            g_clip(0, SCR_W, HANDS_Y0, HANDS_Y1); wipe(bottom); if (!calm) g_clip(0, SCR_W, 0, SCR_H); play_moving(bottom); drawn |= 2;
        }
        ks = q; was_calm = calm; was_play = 1;
    } else {
        static uint32_t kq; k = still_key(); k = bottom_key(&calm); g_clip(0, SCR_W, 0, SCR_H); int part = 0;
        if ((screen == SC_BLIND || screen == SC_SHOP) && !overlay) { mix_state(); mix(vs_can_claim()); mix(use_keys); mix(focus); mix(note_t > 0); mix(since > 66 ? 1 : since); part = !touched && !use_keys && H == kq && since > 66 && consel < 0 && !note_t; kq = H; } else kq = 0; // only the opponent or the goods move
        if (touched || was_play || k != kb) {
            if (part && screen == SC_BLIND) g_clip(3 + G.blind * 82, 89 + G.blind * 82, 0, 170); else if (part) g_clip(0, SCR_W, 0, 64);
            wipe(bottom); render_bottom(bottom); drawn |= 2;
        }
        was_play = 0;
    }
    kb = k; touched = 0; g_clip(0, SCR_W, 0, SCR_H); return drawn;
}
