#include "rules.h"
#include "gfx.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

Run G; Event EV[MAXEV]; int EV_N; double ev_score; int ev_type; char rules_msg[64];

#define C_CHIP RGB(10, 20, 31)
#define C_MULT RGB(31, 9, 9)
#define C_GOLD RGB(31, 25, 6)
#define C_X    RGB(31, 14, 31)
#define C_GREY RGB(22, 22, 24)
#define MSG(...) snprintf(rules_msg, sizeof rules_msg, __VA_ARGS__)

const HandDef HAND[NHANDS] = {
    {"High Card", 5, 1, 10, 1}, {"Pair", 10, 2, 15, 1}, {"Two Pair", 20, 2, 20, 1}, {"Three of a Kind", 30, 3, 20, 2},
    {"Straight", 30, 4, 30, 3}, {"Flush", 35, 4, 15, 2}, {"Full House", 40, 4, 25, 2}, {"Four of a Kind", 60, 7, 30, 3},
    {"Straight Flush", 100, 8, 40, 4}, {"Five of a Kind", 120, 12, 35, 3}, {"Flush House", 140, 14, 40, 4}, {"Flush Five", 160, 16, 50, 3}};

const TrinketDef TRINKET[SPR_T_COUNT] = {
#define T(id, name, desc, rarity, cost) [SPR_T_##id] = {name, desc, rarity, cost},
#include "trinkets.def"
#undef T
};

const BossDef BOSS[SPR_B_COUNT] = {
    {"The Ghoul", "Steals 2 random cards after every hand", 0, 1}, {"The Shade", "All Spades are cursed", 1, 1},
    {"The Hellion", "All Hearts are cursed", 2, 1}, {"The Mummy", "All Diamonds are cursed", 3, 1},
    {"The Bog Body", "All Clubs are cursed", 4, 1}, {"The Vampire", "All face cards are cursed", 5, 2},
    {"The Watcher", "No repeat hand types this round", 6, 3}, {"The Pit Fiend", "Extra large goal", 7, 2},
    {"The Executioner", "You only get 1 hand", 8, 2}, {"The Statue", "You must play 5 cards", 9, 1},
    {"The Phantom", "-2 hand size", 10, 1}, {"The Hungry One", "No discards", 11, 2},
    {"The Spectre", "Base Chips and Mult are halved", 12, 2}, {"The Imp", "Lose $1 per card played", 13, 2},
    {"The Lich", "Every hand you play loses a level", 14, 2}, {"The Glutton", "Only one hand type all round", 15, 2},
    {"Bone Serpent", "You always draw just 3 cards", 16, 4}, {"The Revenant", "Cards you played this ante are cursed", 17, 3},
    {"Toll Keeper", "Your most played hand costs all your money", 18, 5}, {"The Shrouded", "Face cards are dealt face down", 19, 2},
    {"DEATH", "Disables one random trinket every hand", 20, 8},
    {"Skeleton", "Small stakes", 21, 99}, {"Wight King", "High stakes", 22, 99}};
enum { B_GHOUL, B_SHADE, B_HELLION, B_MUMMY, B_BOG, B_VAMPIRE, B_WATCHER, B_FIEND, B_EXEC, B_STATUE, B_PHANTOM, B_HUNGRY, B_SPECTRE, B_IMP,
       B_LICH, B_GLUTTON, B_SERPENT, B_REVENANT, B_TOLL, B_SHROUDED, B_DEATH };

const SpellDef SPELL[CONS_COUNT - NHANDS] = {
    {"Vial of Ink", "Makes up to 2 cards Inked (+30 Chips)", SPR_I_INK, 2}, {"Vial of Fire", "Makes up to 2 cards Blazing (+4 Mult)", SPR_I_FIRE, 2},
    {"Vial of Frost", "Makes 1 card Crystal (X2 Mult, may shatter)", SPR_I_GLASS, 1}, {"Vial of Iron", "Makes 1 card Iron (X1.5 Mult while held)", SPR_I_IRON, 1},
    {"Vial of Gold", "Makes 1 card Gilded ($3 if held at round end)", SPR_I_GOLD, 1}, {"Vial of Light", "Makes 1 card Prism (counts as every suit)", SPR_I_PRISM, 1},
    {"Vial of Dust", "Turns 1 card to Stone (+50 Chips, always scores)", SPR_I_STONE, 1},
    {"Vial of Luck", "Makes up to 2 cards Lucky (may give +20 Mult or $20)", SPR_I_LUCK, 2},
    {"Scroll of Night", "Turns up to 3 cards into Spades", SPR_I_SC_S, 3}, {"Scroll of Blood", "Turns up to 3 cards into Hearts", SPR_I_SC_H, 3},
    {"Scroll of Moss", "Turns up to 3 cards into Clubs", SPR_I_SC_C, 3}, {"Scroll of Sun", "Turns up to 3 cards into Diamonds", SPR_I_SC_D, 3},
    {"Scroll of Power", "Raises up to 2 cards by one rank", SPR_I_UP, 2}, {"Scroll of Ash", "Destroys up to 2 cards", SPR_I_BURN, 2},
    {"Scroll of Echo", "Select 2: the left becomes a copy of the right", SPR_I_COPY, 2}, {"Tomb Riches", "Doubles your money (up to $20)", SPR_I_WEALTH, 0},
    {"Summoning Lamp", "Creates a random trinket (needs room)", SPR_I_SUMMON, 0}, {"Orrery", "Creates up to 2 random Moons", SPR_I_MOONS, 0},
    {"Enchanted Stone", "1 in 4 chance to give a random trinket a special edition", SPR_I_WHEEL, 0},
    {"Body Count", "Earn the sell value of all your trinkets (up to $50)", SPR_I_TITHE, 0},
    {"Scroll of Memory", "Creates a copy of the last spell or moon you used", SPR_I_DEJA, 0},
    {"Hollow Candle", "Makes a random trinket Hollow (+1 trinket slot), but -1 hand size for good", SPR_I_RIFT, 0},
    {"Nameless Soul", "Creates a LEGENDARY trinket (needs room)", SPR_I_SOUL, 0}};

const char *const RELIC[REL_COUNT][2] = {
    {"Wider Shelf", "+1 item for sale in the shop"}, {"Silver Tongue", "Rerolls cost $2 less"}, {"Sixth Sense", "+1 hand each round"},
    {"Quick Fingers", "+1 discard each round"}, {"Extra Finger", "+1 hand size"}, {"Reliquary", "+1 trinket slot"},
    {"Belt Pouch", "+1 consumable slot"}, {"Grave Discount", "Everything is 25% off"}, {"Family Vault", "Interest limit raised to $10"},
    {"Polishing Cloth", "Special editions show up 3 times as often"}, {"Star Chart", "Moon Packs always hold the Moon of your most played hand"},
    {"Grave Tunnel", "Go back 1 ante, but -1 hand each round"}};
const char *const DECKS[DECK_COUNT][2] = {
    {"Crimson Deck", "+1 discard each round"}, {"Drowned Deck", "+1 hand each round"}, {"Gilded Deck", "Start with $10 extra"},
    {"Hollow Deck", "No face cards in the deck"}, {"Void Deck", "+1 trinket slot, -1 hand each round"},
    {"Painted Deck", "Only Spades and Hearts, 26 of each"}, {"Witch's Deck", "+1 consumable slot, start with 2 spells"},
    {"Crooked Deck", "Every rank and suit is random"}, {"Scales Deck", "Chips and Mult are evened out when scoring. Goals are doubled"}};
const char *const STAKE[STAKES][2] = {
    {"Pine Coffin", "The normal game"}, {"Iron Coffin", "The Skeleton pays nothing"}, {"Blood Coffin", "Also, goals climb 25% higher"},
    {"Black Coffin", "Also, 1 discard less each round"}, {"Golden Coffin", "Also, goals climb 60% higher"}};
const char *const ENH_NAME[] = {"", "Inked", "Blazing", "Crystal", "Iron", "Gilded", "Prism", "Stone", "Lucky"};
const char *const ENH_DESC[] = {"", "+30 Chips", "+4 Mult", "X2 Mult, 1 in 4 shatters", "X1.5 Mult while held", "$3 if held at round end", "Counts as every suit",
    "+50 Chips, no rank or suit", "1 in 5: +20 Mult, 1 in 15: $20"};
const char *const ED_NAME[] = {"", "Silver", "Ember", "Haunted", "Hollow"};
const char *const ED_DESC[] = {"", "+50 Chips", "+10 Mult", "X1.5 Mult", "+1 slot"};
const char *const PACK[PK_COUNT][2] = {{"Card Pack", "Pick 1 of 3 playing cards"}, {"Moon Pack", "Pick 1 of 3 Moons, used at once"},
    {"Spell Pack", "Pick 1 of 3 spells"}, {"Trinket Box", "Pick 1 of 2 trinkets"}};
const char *const RARITY[] = {"Common", "Uncommon", "Rare", "Legendary"};
const char *const RANK_NAME[] = {"", "", "2", "3", "4", "5", "6", "7", "8", "9", "10", "Jack", "Queen", "King", "Ace"};
const char *const SUIT_NAME[] = {"Spades", "Hearts", "Clubs", "Diamonds"};

static uint32_t rnd(void) { uint32_t x = G.rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return G.rng = x; }
int rnd_n(int n) { return n > 0 ? (int)((rnd() >> 4) % (uint32_t)n) : 0; }
Versus VS;
int duel(void) { return VS.on && G.blind == 2 && VS.lap >= VS.from; }
// In versus both players must be offered the same things whatever they did before, so each occasion gets its own random numbers.
static void lane(int what)
{
    if (!VS.on) return;
    uint32_t h = VS.seed ^ (uint32_t)(VS.lap * 4096 + G.blind * 1024 + what) * 2654435761u; h ^= h >> 15; h *= 0x85EBCA6Bu; h ^= h >> 13; G.rng = h ? h : 1;
}
static int has(int rel) { return G.relics >> rel & 1; }
static int mini(int a, int b) { return a < b ? a : b; }

// which trinket slot i acts as (the mirrors copy others), or -1 for nothing
static int eff(int i)
{
    for (int hops = 0; i < G.tr_n && hops <= MAXTR && i != G.disabled; hops++) {
        if (G.tr[i].id == SPR_T_PHANTOM) i++;
        else if (G.tr[i].id == SPR_T_REFLECT) { if (!i) return -1; i = 0; }
        else return i;
    }
    return -1;
}
static int count_tr(int id) { int n = 0; for (int i = 0; i < G.tr_n; i++) { int e = eff(i); n += e >= 0 && G.tr[e].id == id; } return n; }
static void grow(int id, int by) { for (int i = 0; i < G.tr_n; i++) if (G.tr[i].id == id && i != G.disabled) G.tr[i].val += by; }
static int chance(int n) { return rnd_n(n) < 1 << count_tr(SPR_T_CLOVER); } // 1 in n
static int count_enh(int e) { int n = 0; for (int i = 0; i < G.deck_n; i++) n += G.deck[i].rank && (e ? G.deck[i].enh == e : G.deck[i].enh > 0); return n; } // 0 = any
static int count_deck(void) { int n = 0; for (int i = 0; i < G.deck_n; i++) n += G.deck[i].rank > 0; return n; }
int curse_off(void) { return G.boss_off || count_tr(SPR_T_SAINT); }
int boss_curse(void) { return !G.in_shop && G.blind == 2 && !duel() && !curse_off(); }
static int bossy(int b) { return G.boss == b && boss_curse(); }
static int most_played(void) { int b = 0; for (int i = 1; i < NHANDS; i++) if (G.played[i] > G.played[b]) b = i; return b; }

static int in(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
int hand_size(void)
{
    int n = 8 + has(REL_FINGERS) + 2 * count_tr(SPR_T_CRYSTAL) + count_tr(SPR_T_FINGER) + 2 * count_tr(SPR_T_PLUME) - count_tr(SPR_T_ACROBAT)
          - 2 * count_tr(SPR_T_BERSERK) - G.hand_loss - 2 * bossy(B_PHANTOM);
    for (int i = 0; i < G.tr_n; i++) { int e = eff(i); if (e >= 0 && G.tr[e].id == SPR_T_TURTLE) n += G.tr[e].val; }
    return in(n, 1, MAXHAND);
}
int max_hands(void)
{
    return bossy(B_EXEC) ? 1 : in(4 + has(REL_HAND) - has(REL_TUNNEL) + (G.deck_id == DECK_BLUE) - (G.deck_id == DECK_VOID) + count_tr(SPR_T_LAMP)
                                  + 3 * count_tr(SPR_T_CLOAK) - count_tr(SPR_T_PLUME), 1, 99);
}
int max_discards(void)
{
    return bossy(B_HUNGRY) || count_tr(SPR_T_CLOAK) ? 0 : in(3 + has(REL_DISCARD) + (G.deck_id == DECK_RED) + 2 * count_tr(SPR_T_FLASK) + count_tr(SPR_T_WINE)
                                                             + 3 * count_tr(SPR_T_ACROBAT) - (G.stake >= 3), 0, 99);
}
int max_trinkets(void)
{
    int n = 5 + has(REL_CASE) + (G.deck_id == DECK_VOID);
    for (int i = 0; i < G.tr_n; i++) n += G.tr[i].ed == ED_HOLLOW;
    return n > MAXTR ? MAXTR : n;
}
int max_cons(void) { return 2 + has(REL_POUCH) + (G.deck_id == DECK_WITCH); }
int max_shop(void) { return 2 + has(REL_SHELF); }

double blind_goal(int ante, int blind)
{
    static const int base[] = {300, 750, 1900, 4500, 9500, 18000, 32000, 50000};
    static const int mul[] = {2, 3, 4};
    double b = ante <= 8 ? base[ante - 1] : 50000 * pow(1.7, (ante - 8) * (1 + (ante - 8) * 0.25));
    if (ante > 8) { double p = pow(10, floor(log10(b)) - 1); b = floor(b / p) * p; }
    double g = b * mul[blind] / 2;
    if (blind == 2 && G.boss == B_FIEND && !curse_off()) g *= 1.75;
    if (blind == 2 && G.boss == B_EXEC && !curse_off()) g *= 0.5;
    if (G.stake >= 2) g = floor(g * (1 + mini(ante - 1, 5) * (G.stake >= 4 ? .12 : .05)) / 5) * 5; // ante 1 stays fair
    return G.deck_id == DECK_SCALES ? g * 2 : g;
}
int blind_reward(int blind) { return !blind && G.stake >= 1 ? 0 : 3 + blind; }

void pick_boss(void)
{
    G.boss_off = 0;
    if (G.ante % 8 == 0) { G.boss = B_DEATH; return; }
    for (int tries = 0;; tries++) {
        int b = rnd_n(B_DEATH);
        if (BOSS[b].minante > G.ante) continue;
        if (tries < 90 && (G.bosses_used >> b & 1)) continue;
        G.bosses_used |= 1u << b; G.boss = b; return;
    }
}

static int random_moon(void) { int m; do m = rnd_n(NHANDS); while (m >= H_FIVE && !G.played[m]); return m; }
static int random_spell(void) { int r = rnd_n(200); return r < 2 ? S_SOUL : r < 6 ? S_RIFT : S_INK + rnd_n(S_RIFT - S_INK); }
static int add_cons(int id) { if (G.cons_n >= max_cons()) return 0; G.cons[G.cons_n++] = id; return 1; }
static int add_card(Card c) { if (G.deck_n >= MAXDECK) return -1; G.deck[G.deck_n] = c; grow(SPR_T_WRAITH, 25); return G.deck_n++; }

static void roll_loot(void)
{
    for (int i = 0; i < 2; i++) {
        do G.loot[i] = rnd_n(LOOT_COUNT); while ((i && G.loot[i] == G.loot[0]) || (G.loot[i] == LOOT_BOSS && (G.ante % 8 == 0 || VS.on)));
        G.loot_arg[i] = random_moon();
    }
}
// new wishes for the trinkets that change every round
static void roll_wishes(void)
{
    G.totem_suit = (G.totem_suit + 1 + rnd_n(3)) % 4; G.keep_suit = rnd_n(4);
    int k; do k = rnd_n(NHANDS); while (k == G.list_type || (k >= H_FIVE && !G.played[k]));
    G.list_type = k; G.idol = (Card){14, SPADE}; G.letter_rank = 11;
    for (int i = 0, tries = 0; i < 2 && tries < 50; tries++) {
        Card c = G.deck[rnd_n(G.deck_n)]; if (!c.rank || c.enh == ENH_STONE) continue;
        if (i++) G.idol = (Card){c.rank, c.suit}; else G.letter_rank = c.rank;
    }
}

void run_new(uint32_t seed, int deck, int stake)
{
    memset(&G, 0, sizeof G);
    G.rng = seed ? seed : 1; for (int i = 0; i < 8; i++) rnd();
    G.deck_id = deck; G.stake = stake; G.money = deck == DECK_GOLD ? 14 : 4; G.ante = 1; G.disabled = G.last_cons = -1;
    for (int s = 0; s < 4; s++) for (int r = 2; r <= 14; r++) {
        if (deck == DECK_HOLLOW && r >= 11 && r < 14) continue;
        Card c = {r, deck == DECK_PAINTED ? s & 1 : s};
        if (deck == DECK_CROOKED) c = (Card){2 + rnd_n(13), rnd_n(4)};
        G.deck[G.deck_n++] = c;
    }
    G.start_n = G.deck_n;
    for (int i = 0; i < NHANDS; i++) G.level[i] = 1;
    if (deck == DECK_WITCH) for (int i = 0; i < 2; i++) add_cons(S_INK + rnd_n(S_WHEEL - S_INK));
    pick_boss(); roll_loot(); roll_wishes();
}

void hand_value(int t, double *c, double *m)
{
    *c = HAND[t].chips + HAND[t].lchips * (G.level[t] - 1); *m = HAND[t].mult + HAND[t].lmult * (G.level[t] - 1);
    if (bossy(B_SPECTRE)) { *c = floor((*c + 1) / 2); *m = floor((*m + 1) / 2); }
}

static int is_face(const Card *c) { return c->enh != ENH_STONE && ((c->rank >= 11 && c->rank <= 13) || count_tr(SPR_T_FACES)); }
int card_chips(int r) { return r == 14 ? 11 : r > 10 ? 10 : r; }
static int is_suit(const Card *c, int s)
{
    if (c->enh == ENH_STONE) return 0;
    return c->suit == s || c->enh == ENH_PRISM || (!((c->suit ^ s) & 1) && count_tr(SPR_T_DYE)); // suits 0 and 2 are black, 1 and 3 red
}

int debuffed(const Card *c)
{
    if (!boss_curse()) return 0;
    static const int8_t cursed[] = {[B_SHADE] = SPADE, [B_HELLION] = HEART, [B_MUMMY] = DIAMOND, [B_BOG] = CLUB};
    if (G.boss >= B_SHADE && G.boss <= B_BOG) return c->enh != ENH_STONE && (c->suit == cursed[G.boss] || c->enh == ENH_PRISM);
    return (G.boss == B_VAMPIRE && is_face(c)) || (G.boss == B_REVENANT && c->played);
}
int face_down(const Card *c) { return bossy(B_SHROUDED) && is_face(c); }

int eval_hand(const Card *c, int n, int *mask)
{
    int cnt[15] = {0}, full = (1 << n) - 1, need = count_tr(SPR_T_DECK) ? 4 : 5, gap = count_tr(SPR_T_HOOK) > 0, stones = 0;
    *mask = 0;
    if (!n) return H_HIGH;
    for (int i = 0; i < n; i++) if (c[i].enh == ENH_STONE) stones |= 1 << i; else cnt[c[i].rank]++;
    int best = 0, second = 0, br = 0, sr = 0;
    for (int r = 14; r >= 2; r--) {
        if (cnt[r] > best) { second = best; sr = br; best = cnt[r]; br = r; }
        else if (cnt[r] > second) { second = cnt[r]; sr = r; }
    }
    int fl = 0, st = 0, fmask = 0, smask = 0;
    for (int s = 0; s < 4 && !fl && n >= need; s++) {
        int m = 0, k = 0;
        for (int i = 0; i < n; i++) if (is_suit(&c[i], s)) { m |= 1 << i; k++; }
        if (k >= need) { fl = 1; fmask = m; }
    }
    #define HAS(r) ((r) >= 1 && cnt[(r) == 1 ? 14 : (r)])
    for (int top = 14; top >= need && !st && n >= need; top--) {
        int m = 0, k = 0;
        for (int r = top; HAS(r); r -= HAS(r - 1) || !gap ? 1 : 2) {
            for (int i = 0; i < n; i++) if (c[i].enh != ENH_STONE && c[i].rank == (r == 1 ? 14 : r)) m |= 1 << i;
            k++;
        }
        if (k >= need) { st = 1; smask = m; }
    }
    int t;
    if (best >= 5) t = fl ? H_FLUSHFIVE : H_FIVE;
    else if (best == 3 && second == 2 && fl) t = H_FLUSHHOUSE;
    else if (fl && st) t = H_SFLUSH;
    else if (best == 4) t = H_FOUR;
    else if (best == 3 && second == 2) t = H_FULL;
    else if (fl) t = H_FLUSH;
    else if (st) t = H_STRAIGHT;
    else if (best == 3) t = H_THREE;
    else if (best == 2) t = second == 2 ? H_TWOPAIR : H_PAIR;
    else t = H_HIGH;
    switch (t) {
    case H_FLUSHFIVE: case H_FIVE: case H_FLUSHHOUSE: case H_FULL: *mask = full; break;
    case H_SFLUSH: *mask = fmask | smask; break;
    case H_FLUSH: *mask = fmask; break;
    case H_STRAIGHT: *mask = smask; break;
    case H_HIGH: for (int i = 0; i < n; i++) if (c[i].enh != ENH_STONE && c[i].rank == br) { *mask = 1 << i; break; } break;
    default: for (int i = 0; i < n; i++) if (c[i].enh != ENH_STONE && (c[i].rank == br || (t == H_TWOPAIR && c[i].rank == sr))) *mask |= 1 << i;
    }
    *mask |= count_tr(SPR_T_WATER) ? full : stones;
    return t;
}

static void shuffle(uint8_t *a, int n) { for (int i = n - 1; i > 0; i--) { int j = rnd_n(i + 1); uint8_t t = a[i]; a[i] = a[j]; a[j] = t; } }

static void pick_disabled(void) { G.disabled = -1; if (bossy(B_DEATH) && G.tr_n) G.disabled = rnd_n(G.tr_n); }

static void compact(void)
{
    int n = 0;
    for (int i = 0; i < G.deck_n; i++) if (G.deck[i].rank) G.deck[n++] = G.deck[i];
    G.deck_n = n;
}
static void remove_trinket(int i)
{
    for (; i < G.tr_n - 1; i++) G.tr[i] = G.tr[i + 1];
    G.tr_n--;
}

static Offer mk_trinket(int rar);
static Card random_card(int enh_pct) { return (Card){2 + rnd_n(13), rnd_n(4), rnd_n(100) < enh_pct ? 1 + rnd_n(ENH_COUNT - 1) : 0}; }

// Trinkets that act when a fight starts. Returns how many cards were added that should be drawn first (the last ones of the deck).
static int fight_start(void)
{
    int first = 0;
    for (int i = 0; i < G.tr_n; i++) {
        Trinket *q = &G.tr[i]; int e = eff(i);
        if (q->id == SPR_T_ROPE) q->val = 100;
        if (q->id == SPR_T_KNIFE && i + 1 < G.tr_n) { q->val += 2 * sell_value(q + 1); MSG("The Ritual Knife eats: %s", TRINKET[q[1].id].name); remove_trinket(i + 1); }
        if (q->id == SPR_T_MADNESS && G.blind != 2) {
            q->val += 50; if (G.tr_n < 2) continue;
            int k = rnd_n(G.tr_n - 1); k += k >= i; MSG("Madness destroys: %s", TRINKET[G.tr[k].id].name); remove_trinket(k); i -= k < i; continue;
        }
        if (e < 0) continue;
        switch (G.tr[e].id) {
        case SPR_T_PILLAR: { Card c = random_card(0); c.enh = ENH_STONE; if (add_card(c) >= 0) MSG("A Stone card joins your deck"); break; }
        case SPR_T_ROBBERS: for (int k = 0; k < 2; k++) { Offer o = mk_trinket(0); if (!gain(&o)) MSG("The robber brings: %s", TRINKET[o.id].name); } break;
        case SPR_T_TAROT: { int id = random_spell(); if (add_cons(id)) MSG("The cards whisper: %s", cons_name(id)); break; }
        }
    }
    for (int k = count_tr(SPR_T_DECREE); k > 0; k--) if (add_card(random_card(100)) >= 0) first++;
    return first;
}

void round_start(void)
{
    rules_msg[0] = 0; G.in_shop = 0; G.disabled = -1; compact(); lane(1); int first = fight_start();
    G.goal = blind_goal(G.ante, G.blind); G.score = 0; G.round_types = 0; G.hands_played = G.discards_used = 0;
    G.hands = max_hands(); G.discards = max_discards(); G.hand_n = 0; G.draw_n = G.deck_n; G.draw_left = MAXHAND;
    for (int i = 0; i < G.deck_n; i++) G.draw[i] = i;
    lane(2); shuffle(G.draw, G.draw_n - first); pick_disabled();
}

int draw_card(void)
{
    int three = bossy(B_SERPENT) && G.draw_left <= 3; // after the first deal the hand can shrink or grow
    if (G.hand_n >= (three ? MAXHAND : hand_size()) || !G.draw_n || (three && !G.draw_left)) return -1;
    if (three) G.draw_left--;
    G.hand[G.hand_n++] = G.draw[--G.draw_n];
    return G.hand_n - 1;
}

void sort_hand(int by_suit)
{
    for (int i = 1; i < G.hand_n; i++) for (int j = i; j > 0; j--) {
        Card a = G.deck[G.hand[j - 1]], b = G.deck[G.hand[j]];
        int ka = by_suit ? (3 - a.suit) * 16 + a.rank : a.rank * 4 - a.suit, kb = by_suit ? (3 - b.suit) * 16 + b.rank : b.rank * 4 - b.suit;
        if (a.enh == ENH_STONE) ka = 0;
        if (b.enh == ENH_STONE) kb = 0;
        if (face_down(&a)) ka = -1; // do not give away what is hidden
        if (face_down(&b)) kb = -1;
        if (ka >= kb) break;
        uint8_t t = G.hand[j]; G.hand[j] = G.hand[j - 1]; G.hand[j - 1] = t;
    }
}

static void remove_sel(const int *sel, int n)
{
    int k = 0;
    for (int i = 0; i < G.hand_n; i++) {
        int hit = 0; for (int j = 0; j < n; j++) hit |= sel[j] == i;
        if (!hit) G.hand[k++] = G.hand[i];
    }
    G.hand_n = k;
}
static void destroy_card(int deck_i)
{
    if (is_face(&G.deck[deck_i])) grow(SPR_T_CROWN, 100);
    G.deck[deck_i].rank = 0; grow(SPR_T_BOOK, 25);
}

const char *play_error(const int *sel, int n)
{
    if (!n) return "Select some cards first";
    if (bossy(B_STATUE) && n != 5) return "The Statue demands 5 cards";
    if (bossy(B_WATCHER) || (bossy(B_GLUTTON) && G.round_types)) {
        Card c[5]; int m; for (int i = 0; i < n; i++) c[i] = G.deck[G.hand[sel[i]]];
        int seen = G.round_types >> eval_hand(c, n, &m) & 1;
        if (seen && G.boss == B_WATCHER) return "The Watcher has seen that hand";
        if (!seen && G.boss == B_GLUTTON) return "The Glutton only eats one hand type";
    }
    return NULL;
}

// ------------------------------------------------------------------ scoring

static double chips, mult;
static void ev(int type, int who, int snd, uint16_t col, const char *txt)
{
    if (EV_N >= MAXEV) return;
    Event *e = &EV[EV_N++];
    e->type = type; e->who = who; e->snd = snd; e->col = col; e->chips = chips; e->mult = mult;
    snprintf(e->text, sizeof e->text, "%s", txt);
}
static void add_chips(int type, int who, int n) { char b[16]; chips += n; snprintf(b, 16, "+%d", n); ev(type, who, SFX_CHIP, C_CHIP, b); }
static void add_mult(int type, int who, int n) { char b[16]; mult += n; snprintf(b, 16, "+%d", n); ev(type, who, SFX_CHIP2, C_MULT, b); }
static void x_mult(int type, int who, int pct) // pct: 150 = X1.5
{
    char b[16]; mult = mult * pct / 100;
    if (pct % 100 == 0) snprintf(b, 16, "X%d", pct / 100); else if (pct % 10 == 0) snprintf(b, 16, "X%d.%d", pct / 100, pct / 10 % 10);
    else snprintf(b, 16, "X%d.%02d", pct / 100, pct % 100);
    ev(type, who, SFX_STACK2, C_X, b);
}
static void cash(int type, int who, int n) { char b[16]; G.money += n; snprintf(b, 16, n < 0 ? "-$%d" : "+$%d", n < 0 ? -n : n); ev(type, who, SFX_COINS, C_GOLD, b); }
static void spell_event(int type, int who) { if (add_cons(random_spell())) ev(type, who, SFX_FAN, C_X, "+Spell"); }

typedef struct { int type, mask, pairs, threes, fours, flush, straight, ace, seen, top; } HandInfo; // top = was the most played type

// what trinket e does each time card c (slot i of the played hand) scores
static void score_card(int e, int i, Card *c, uint8_t deck_i, int first_face)
{
    int r = c->enh == ENH_STONE ? 0 : c->rank, face = is_face(c);
    switch (G.tr[e].id) {
    case SPR_T_ROS_H: if (is_suit(c, HEART)) add_mult(EV_CARD, i, 3); break;
    case SPR_T_ROS_S: if (is_suit(c, SPADE)) add_mult(EV_CARD, i, 3); break;
    case SPR_T_ROS_D: if (is_suit(c, DIAMOND)) add_mult(EV_CARD, i, 3); break;
    case SPR_T_ROS_C: if (is_suit(c, CLUB)) add_mult(EV_CARD, i, 3); break;
    case SPR_T_ARROW: if (is_suit(c, SPADE)) add_chips(EV_CARD, i, 50); break;
    case SPR_T_CUDGEL: if (is_suit(c, CLUB)) add_mult(EV_CARD, i, 7); break;
    case SPR_T_GEM: if (is_suit(c, DIAMOND)) cash(EV_CARD, i, 1); break;
    case SPR_T_DROP: if (is_suit(c, HEART) && chance(2)) x_mult(EV_CARD, i, 150); break;
    case SPR_T_TOTEM: if (is_suit(c, G.totem_suit)) x_mult(EV_CARD, i, 150); break;
    case SPR_T_LANTERN: if (face) add_chips(EV_CARD, i, 30); break;
    case SPR_T_GRIN: if (face) add_mult(EV_CARD, i, 5); break;
    case SPR_T_MASK: if (face && chance(2)) cash(EV_CARD, i, 1); break;
    case SPR_T_PORTRAIT: if (first_face) x_mult(EV_CARD, i, 200); break;
    case SPR_T_SCEPTRE: if (r == 12 || r == 13) x_mult(EV_CARD, i, 200); break;
    case SPR_T_PHIAL: if (r == 14) { add_chips(EV_CARD, i, 20); add_mult(EV_CARD, i, 4); } break;
    case SPR_T_EVEN: if (r && r <= 10 && r % 2 == 0) add_mult(EV_CARD, i, 4); break;
    case SPR_T_ODD: if (r == 14 || (r < 10 && r % 2)) add_chips(EV_CARD, i, 30); break;
    case SPR_T_SNAIL: if (r == 14 || r == 2 || r == 3 || r == 5 || r == 8) add_mult(EV_CARD, i, 8); break;
    case SPR_T_ELVEN: if (r == 10 || r == 4) { add_chips(EV_CARD, i, 10); add_mult(EV_CARD, i, 4); } break;
    case SPR_T_SPIDER: if (r == 8 && chance(4)) spell_event(EV_CARD, i); break;
    case SPR_T_IDOL: if (r == G.idol.rank && is_suit(c, G.idol.suit)) x_mult(EV_CARD, i, 200); break;
    case SPR_T_TICKET: if (c->enh == ENH_GOLD) cash(EV_CARD, i, 4); break;
    case SPR_T_TINY: if (r == 2) { G.tr[e].val += 8; ev(EV_TRINKET, e, SFX_PLACE2, C_CHIP, "Grows!"); } break;
    case SPR_T_STAFF: if (c->bonus <= 250) { c->bonus += 5; G.deck[deck_i].bonus = c->bonus; ev(EV_CARD, i, SFX_PLACE2, C_CHIP, "Upgrade"); } break;
    }
}

// what trinket e does for card h, held in the hand while another hand scores
static void score_held(int e, int h, const Card *c, int lowest)
{
    if (c->enh == ENH_STONE) return;
    switch (G.tr[e].id) {
    case SPR_T_EYE_C: if (c->rank == 13) x_mult(EV_HELD, h, 150); break;
    case SPR_T_LOCKET: if (c->rank == 12) add_mult(EV_HELD, h, 13); break;
    case SPR_T_CREST: if (is_face(c) && chance(2)) cash(EV_HELD, h, 1); break;
    case SPR_T_FIST: if (h == lowest) add_mult(EV_HELD, h, 2 * card_chips(c->rank)); break;
    }
}

// what trinket e, sitting in (or copied by) slot j, adds to the whole hand
static void score_trinket(int e, int j, const HandInfo *h, const Card *c, int n, int curse)
{
    Trinket *q = &G.tr[e]; int v = q->val;
    switch (q->id) {
    case SPR_T_KEY: add_mult(EV_TRINKET, j, 4); break;
    case SPR_T_BONE: if (h->pairs) add_mult(EV_TRINKET, j, 8); break;
    case SPR_T_CHUNK: if (h->threes) add_mult(EV_TRINKET, j, 12); break;
    case SPR_T_BLADES: if (h->pairs > 1) add_mult(EV_TRINKET, j, 10); break;
    case SPR_T_WHIP: if (h->straight) add_mult(EV_TRINKET, j, 12); break;
    case SPR_T_ORB: if (h->flush) add_mult(EV_TRINKET, j, 10); break;
    case SPR_T_SHOES: if (h->pairs) add_chips(EV_TRINKET, j, 50); break;
    case SPR_T_TRIDENT: if (h->threes) add_chips(EV_TRINKET, j, 100); break;
    case SPR_T_GLOVES: if (h->pairs > 1) add_chips(EV_TRINKET, j, 80); break;
    case SPR_T_HORN: if (h->straight) add_chips(EV_TRINKET, j, 100); break;
    case SPR_T_GRAPES: if (h->flush) add_chips(EV_TRINKET, j, 80); break;
    // counters
    case SPR_T_CHEESE: case SPR_T_RUNE: case SPR_T_BOX: case SPR_T_CUBE: case SPR_T_KEEP: case SPR_T_TINY: if (v > 0) add_chips(EV_TRINKET, j, v); break;
    case SPR_T_JERKY: case SPR_T_HEAD: case SPR_T_KNIFE: case SPR_T_GOURD: case SPR_T_REFUSAL: case SPR_T_FLASH: case SPR_T_TROUSERS:
        if (v > 0) add_mult(EV_TRINKET, j, v);
        break;
    case SPR_T_BOOK: case SPR_T_HAT: case SPR_T_MADNESS: case SPR_T_FANG: case SPR_T_WRAITH: case SPR_T_OBELISK: case SPR_T_CAT: case SPR_T_PYRE:
    case SPR_T_SAUSAGE: case SPR_T_SHARD: case SPR_T_ROPE: case SPR_T_CROWN: case SPR_T_YORICK: if (v > 100) x_mult(EV_TRINKET, j, v); break;
    // the state of the round and the run
    case SPR_T_STONE: if (G.discards) add_chips(EV_TRINKET, j, 30 * G.discards); break;
    case SPR_T_FAN: if (!G.discards) add_mult(EV_TRINKET, j, 15); break;
    case SPR_T_HOARD: if (G.money > 0) add_chips(EV_TRINKET, j, 2 * G.money); break;
    case SPR_T_IRONBOOTS: if (G.money >= 5) add_mult(EV_TRINKET, j, 2 * (G.money / 5)); break;
    case SPR_T_JESTER: add_mult(EV_TRINKET, j, 3 * G.tr_n); break;
    case SPR_T_SLICE: if (n <= 3) add_mult(EV_TRINKET, j, 20); break;
    case SPR_T_FICKLE: add_mult(EV_TRINKET, j, rnd_n(24)); break;
    case SPR_T_BANANA: add_mult(EV_TRINKET, j, 15); break;
    case SPR_T_NOVA: add_mult(EV_TRINKET, j, G.played[h->type]); break;
    case SPR_T_BUCKLER: if (G.draw_n) add_chips(EV_TRINKET, j, 2 * G.draw_n); break;
    case SPR_T_BERSERK: add_chips(EV_TRINKET, j, 250); break;
    case SPR_T_GRANITE: { int k = count_enh(ENH_STONE); if (k) add_chips(EV_TRINKET, j, 25 * k); break; }
    case SPR_T_EROSION: { int k = G.start_n - count_deck(); if (k > 0) add_mult(EV_TRINKET, j, 4 * k); break; }
    case SPR_T_FORTUNE: if (G.spells_used) add_mult(EV_TRINKET, j, G.spells_used); break;
    case SPR_T_CUTLASS: { int k = 0; for (int i = 0; i < G.tr_n; i++) k += i == e ? 0 : sell_value(&G.tr[i]); if (k) add_mult(EV_TRINKET, j, k); break; }
    // multipliers
    case SPR_T_APPLE: case SPR_T_AMBROSIA: x_mult(EV_TRINKET, j, 300); break;
    case SPR_T_SKULL: x_mult(EV_TRINKET, j, 400); break;
    case SPR_T_EYE_M: if (!G.hands) x_mult(EV_TRINKET, j, 300); break;
    case SPR_T_RING_PAIR: if (h->pairs) x_mult(EV_TRINKET, j, 200); break;
    case SPR_T_RING_THREE: if (h->threes) x_mult(EV_TRINKET, j, 300); break;
    case SPR_T_RING_FOUR: if (h->fours) x_mult(EV_TRINKET, j, 400); break;
    case SPR_T_RING_STR: if (h->straight) x_mult(EV_TRINKET, j, 300); break;
    case SPR_T_RING_FLUSH: if (h->flush) x_mult(EV_TRINKET, j, 200); break;
    case SPR_T_LEDGER: if (v % 6 == 0) x_mult(EV_TRINKET, j, 400); break;
    case SPR_T_SHARP: if (h->seen) x_mult(EV_TRINKET, j, 300); break;
    case SPR_T_GOLEM: { int k = count_enh(ENH_IRON); if (k) x_mult(EV_TRINKET, j, 100 + 20 * k); break; }
    case SPR_T_SKIPPER: if (G.skips) x_mult(EV_TRINKET, j, 100 + 25 * G.skips); break;
    case SPR_T_MANUAL: if (count_enh(0) >= 16) x_mult(EV_TRINKET, j, 300); break;
    case SPR_T_HOLLOW: { int k = max_trinkets() - G.tr_n; for (int i = 0; i < G.tr_n; i++) k += G.tr[i].id == SPR_T_HOLLOW; if (k > 1) x_mult(EV_TRINKET, j, 100 * k); break; }
    case SPR_T_SLATE: {
        int ok = 1; for (int i = 0; i < G.hand_n; i++) { const Card *k = &G.deck[G.hand[i]]; ok &= is_suit(k, SPADE) || is_suit(k, CLUB); }
        if (ok) x_mult(EV_TRINKET, j, 300);
        break;
    }
    case SPR_T_FLOWERS: case SPR_T_DOUBLE: {
        int suits = 0, wild = 0, k = 0;
        for (int i = 0; i < n; i++) if ((h->mask >> i & 1) && c[i].enh != ENH_STONE) { if (c[i].enh == ENH_PRISM) wild++; else suits |= 1 << c[i].suit; }
        for (int s = 0; s < 4; s++) k += suits >> s & 1;
        if (q->id == SPR_T_FLOWERS && k + wild >= 4) x_mult(EV_TRINKET, j, 300);
        if (q->id == SPR_T_DOUBLE && ((suits >> CLUB & 1) || wild) && (suits & ~(1 << CLUB) || wild) && k + wild > 1) x_mult(EV_TRINKET, j, 200);
        break;
    }
    // money and spells
    case SPR_T_CAPE: if (curse) cash(EV_TRINKET, j, 8); break;
    case SPR_T_LIST: if (h->type == G.list_type) cash(EV_TRINKET, j, 4); break;
    case SPR_T_PASSAGE: if (h->straight && h->ace) spell_event(EV_TRINKET, j); break;
    case SPR_T_BREAD: if (G.money <= 4) spell_event(EV_TRINKET, j); break;
    case SPR_T_SEANCE: if (h->type == H_SFLUSH) { spell_event(EV_TRINKET, j); spell_event(EV_TRINKET, j); } break;
    }
}

// trinkets that change before the scoring starts
static void before_scoring(const HandInfo *h, Card *c, const uint8_t *idx, int n)
{
    int faces = 0, common = 1;
    for (int i = 0; i < n; i++) if (h->mask >> i & 1) faces += is_face(&c[i]);
    for (int i = 0; i < NHANDS; i++) if (i != h->type && G.played[i] >= G.played[h->type]) common = 0;
    for (int i = 0; i < G.tr_n; i++) {
        Trinket *q = &G.tr[i]; int up = 0; uint16_t col = C_MULT;
        if (i == G.disabled) continue;
        switch (q->id) {
        case SPR_T_HEAD: if (!faces) up = 2; break;
        case SPR_T_RUNE: if (h->straight) up = 15; col = C_CHIP; break;
        case SPR_T_CUBE: if (n == 4) up = 4; col = C_CHIP; break;
        case SPR_T_GOURD: up = 1; break;
        case SPR_T_TROUSERS: if (h->pairs > 1) up = 2; break;
        case SPR_T_LEDGER: q->val++; break;
        case SPR_T_OBELISK: if (common) { if (q->val > 100) ev(EV_TRINKET, i, SFX_SHOVE, C_GREY, "Crumbles"); q->val = 100; } else { up = 20; col = C_X; } break;
        case SPR_T_FANG: for (int k = 0; k < n; k++) if ((h->mask >> k & 1) && c[k].enh && !debuffed(&c[k])) { up += 10; c[k].enh = G.deck[idx[k]].enh = 0; } col = C_X; break;
        case SPR_T_GILDING: {
            int hit = 0;
            for (int k = 0; k < n; k++) if ((h->mask >> k & 1) && is_face(&c[k]) && !debuffed(&c[k])) { c[k].enh = G.deck[idx[k]].enh = ENH_GOLD; hit = 1; }
            if (hit) ev(EV_TRINKET, i, SFX_COINS, C_GOLD, "Gilded!");
            break;
        }
        }
        int e = eff(i);
        if (e >= 0 && G.tr[e].id == SPR_T_STARORB && chance(4) && G.level[h->type] < 99) { G.level[h->type]++; hand_value(h->type, &chips, &mult); ev(EV_TRINKET, i, SFX_FAN, C_X, "Level up!"); }
        if (up) { q->val += up; ev(EV_TRINKET, i, SFX_PLACE2, col, "Grows!"); }
    }
}

void rules_play(const int *sel, int n)
{
    uint8_t idx[5]; Card c[5]; HandInfo h = {0}; int curse = 0;
    for (int i = 0; i < n; i++) { idx[i] = G.hand[sel[i]]; c[i] = G.deck[idx[i]]; }
    int t = h.type = ev_type = eval_hand(c, n, &h.mask), first = G.hands_played == 0;
    h.seen = G.round_types >> t & 1; h.top = 1; for (int i = 0; i < NHANDS; i++) if (G.played[i] > G.played[t]) h.top = 0;
    EV_N = 0; rules_msg[0] = 0; G.hands--; G.hands_played++; G.played[t]++; G.round_types |= 1 << t; G.draw_left = 3;
    for (int i = 0; i < n; i++) { curse |= debuffed(&c[i]); G.deck[idx[i]].played = 1; }
    remove_sel(sel, n);
    if (bossy(B_LICH) && G.level[t] > 1) { G.level[t]--; curse = 1; }
    hand_value(t, &chips, &mult);
    ev(EV_BASE, 0, SFX_PLACE, 0, "");
    if (bossy(B_IMP) && G.money > 0) { cash(EV_BASE, 1, -mini(n, G.money)); curse = 1; }
    if (bossy(B_TOLL) && h.top && G.money > 0) { cash(EV_BASE, 1, -G.money); curse = 1; }
    curse |= bossy(B_SPECTRE) || G.disabled >= 0;

    int cnt[15] = {0};
    for (int i = 0; i < n; i++) if (c[i].enh != ENH_STONE) { cnt[c[i].rank]++; h.ace |= c[i].rank == 14; }
    for (int r = 2; r < 15; r++) { h.pairs += cnt[r] >= 2; h.threes += cnt[r] >= 3; h.fours += cnt[r] >= 4; }
    h.flush = t == H_FLUSH || t == H_SFLUSH || t == H_FLUSHHOUSE || t == H_FLUSHFIVE; h.straight = t == H_STRAIGHT || t == H_SFLUSH;
    before_scoring(&h, c, idx, n);

    int firstcard = 1, first_face = -1, again = count_tr(SPR_T_BREW) + (G.hands ? 0 : count_tr(SPR_T_DUSK));
    for (int i = 0; i < n; i++) {
        if (!(h.mask >> i & 1)) continue;
        if (debuffed(&c[i])) { ev(EV_CARD, i, SFX_SHOVE, C_GREY, "Cursed"); firstcard = 0; continue; }
        int r = c[i].enh == ENH_STONE ? 0 : c[i].rank, face = is_face(&c[i]);
        if (face && first_face < 0) first_face = i;
        int reps = 1 + again + (firstcard ? 2 * count_tr(SPR_T_MIRROR) : 0) + (r >= 2 && r <= 5 ? count_tr(SPR_T_RAT) : 0) + (face ? count_tr(SPR_T_STAGE) : 0); firstcard = 0;
        for (int k = 0; k < reps; k++) {
            if (k) ev(EV_CARD, i, SFX_SLIDE2, C_GREY, "Again!");
            add_chips(EV_CARD, i, (r ? card_chips(r) : 50) + c[i].bonus + (c[i].enh == ENH_INK ? 30 : 0));
            if (c[i].enh == ENH_FIRE) add_mult(EV_CARD, i, 4);
            if (c[i].enh == ENH_GLASS) x_mult(EV_CARD, i, 200);
            if (c[i].enh == ENH_LUCKY) {
                int a = chance(5), b = chance(15);
                if (a) add_mult(EV_CARD, i, 20);
                if (b) cash(EV_CARD, i, 20);
                if (a || b) grow(SPR_T_CAT, 25);
            }
            for (int j = 0; j < G.tr_n; j++) { int e = eff(j); if (e >= 0) score_card(e, i, &c[i], idx[i], i == first_face); }
        }
    }
    int lowest = -1, held = 1 + count_tr(SPR_T_CAMEO);
    for (int i = 0; i < G.hand_n; i++) { const Card *q = &G.deck[G.hand[i]]; if (q->enh != ENH_STONE && (lowest < 0 || q->rank <= G.deck[G.hand[lowest]].rank)) lowest = i; }
    for (int i = 0; i < G.hand_n; i++) {
        const Card *q = &G.deck[G.hand[i]];
        if (debuffed(q)) continue;
        for (int k = 0; k < held; k++) {
            if (q->enh == ENH_IRON) x_mult(EV_HELD, i, 150);
            for (int j = 0; j < G.tr_n; j++) { int e = eff(j); if (e >= 0) score_held(e, i, q, lowest); }
        }
    }
    int collectors = count_tr(SPR_T_COLLECTOR);
    for (int j = 0; j < G.tr_n; j++) {
        if (j == G.disabled) { ev(EV_TRINKET, j, SFX_SHOVE, C_GREY, "Disabled"); continue; }
        int e = eff(j); if (e >= 0) score_trinket(e, j, &h, c, n, curse);
        if (G.tr[j].ed == ED_SILVER) add_chips(EV_TRINKET, j, 50);
        if (G.tr[j].ed == ED_EMBER) add_mult(EV_TRINKET, j, 10);
        if (G.tr[j].ed == ED_HAUNTED) x_mult(EV_TRINKET, j, 150);
        for (int k = 0; k < collectors && TRINKET[G.tr[j].id].rarity == 1; k++) x_mult(EV_TRINKET, j, 150);
    }
    if (G.deck_id == DECK_SCALES) { chips = mult = floor((chips + mult) / 2); ev(EV_BASE, 1, SFX_STACK2, C_X, "Balanced"); }
    ev_score = floor(chips * mult + 0.5);
    ev(EV_TOTAL, 0, SFX_STACK, 0, "");

    // aftermath
    for (int i = 0; i < n; i++)
        if ((h.mask >> i & 1) && c[i].enh == ENH_GLASS && !debuffed(&c[i]) && chance(4)) { destroy_card(idx[i]); grow(SPR_T_SHARD, 75); ev(EV_BREAK, i, SFX_DICE, C_CHIP, "Shatters!"); }
    if (n == 1 && first) {
        Card *d = &G.deck[idx[0]]; Card copy = c[0]; copy.played = 0; // copies are made even if the original goes away
        for (int k = count_tr(SPR_T_BLOOD); k > 0; k--) { int a = add_card(copy); if (a < 0) break; if (G.hand_n < MAXHAND) G.hand[G.hand_n++] = a; ev(EV_CARD, 0, SFX_FAN, C_X, "Copied!"); }
        if (count_tr(SPR_T_SCYTHE) && d->rank) { destroy_card(idx[0]); G.money += 3; ev(EV_BREAK, 0, SFX_DICE, C_GOLD, "Reaped +$3"); }
        if (count_tr(SPR_T_THIRDEYE) && d->rank == 6 && d->enh != ENH_STONE) { destroy_card(idx[0]); ev(EV_BREAK, 0, SFX_DICE, C_X, "Seen!"); spell_event(EV_CARD, 0); }
    }
    for (int j = G.tr_n - 1; j >= 0; j--) {
        Trinket *q = &G.tr[j];
        if (j == G.disabled) continue;
        if (q->id == SPR_T_SKULL && G.money > 0) cash(EV_TRINKET, j, -1);
        if (q->id == SPR_T_CHEESE) { q->val -= 10; ev(EV_TRINKET, j, SFX_SHOVE, C_GREY, q->val > 0 ? "-10" : "Eaten!"); }
        if (q->id == SPR_T_BREW && --q->val <= 0) ev(EV_TRINKET, j, SFX_SHOVE, C_GREY, "Empty!");
    }
    for (int j = G.tr_n - 1; j >= 0; j--) if ((G.tr[j].id == SPR_T_CHEESE || G.tr[j].id == SPR_T_BREW) && G.tr[j].val <= 0) remove_trinket(j);
    G.score += ev_score;
    if (ev_score > G.best) { G.best = ev_score; G.best_type = t; }
    pick_disabled();
}

void rules_discard(const int *sel, int n)
{
    Card c[5]; int faces = 0, jacks = 0, letters = 0, keeps = 0, mask; rules_msg[0] = 0;
    for (int i = 0; i < n; i++) {
        c[i] = G.deck[G.hand[sel[i]]]; int plain = c[i].enh != ENH_STONE;
        faces += is_face(&c[i]); jacks += plain && c[i].rank == 11; letters += plain && c[i].rank == G.letter_rank; keeps += is_suit(&c[i], G.keep_suit);
    }
    int up = G.discards_used ? 0 : count_tr(SPR_T_OFFERING), earned = (faces >= 3 ? 5 * count_tr(SPR_T_FACELESS) : 0) + 5 * letters * count_tr(SPR_T_LETTER);
    if (up) { int t = eval_hand(c, n, &mask); if (G.level[t] < 90) G.level[t] += up; MSG("%s is now level %d", HAND[t].name, G.level[t]); }
    if (earned) { G.money += earned; MSG("You earn $%d", earned); }
    G.discards--; G.discards_used++; G.draw_left = 3;
    for (int i = G.tr_n - 1; i >= 0; i--) {
        Trinket *q = &G.tr[i]; if (i == G.disabled) continue;
        switch (q->id) {
        case SPR_T_BOX: q->val += 8 * n; break;
        case SPR_T_KEEP: q->val += 3 * keeps; break;
        case SPR_T_ROPE: q->val += 50 * jacks; break;
        case SPR_T_GOURD: if (q->val > 0) q->val--; break;
        case SPR_T_YORICK: q->y += n; if (q->y >= 23) { q->y -= 23; q->val += 100; MSG("The poor fellow grins wider"); } break;
        case SPR_T_SAUSAGE: q->val -= n; if (q->val <= 100) { MSG("The Blood Sausage is all eaten"); remove_trinket(i); } break;
        }
    }
    remove_sel(sel, n);
}

int boss_hook(void)
{
    if (!bossy(B_GHOUL)) return 0;
    int k = 0;
    for (; k < 2 && G.hand_n; k++) { int s = rnd_n(G.hand_n); remove_sel(&s, 1); }
    return k;
}

// ------------------------------------------------------------------ between rounds

static int line(CashLine *o, int n, const char *w, int amt)
{
    if (n == MAXCASH) { o[n - 1].amount += amt; snprintf(o[n - 1].what, sizeof o->what, "And more"); return n; }
    snprintf(o[n].what, sizeof o[n].what, "%s", w); o[n].amount = amt; return n + 1;
}

int round_cashout(CashLine *o)
{
    int n = 0, gold = 0, nines = 0, moons = 0, total = 0;
    int res = VS.on ? VS.result : VR_WON;
    static const char *const HOW[] = {0, "Blind lost", "Duel won", "Duel lost", "Duel drawn"};
    n = line(o, n, res ? HOW[res] : G.blind == 2 ? "Boss defeated" : "Blind beaten", res == VR_FAILED || res == VR_DUEL_LOST ? 0 : blind_reward(G.blind));
    if (res == VR_DUEL_LOST) n = line(o, n, "Comeback money", 4 * VS.lost);
    if (G.hands) n = line(o, n, "Unused hands", G.hands);
    int per5 = G.money > 0 ? mini(G.money / 5, has(REL_VAULT) ? 10 : 5) : 0;
    if (per5) n = line(o, n, "Interest", per5 * (1 + count_tr(SPR_T_MOONSTONE)));
    for (int i = 0; i < G.hand_n; i++) gold += G.deck[G.hand[i]].enh == ENH_GOLD && !debuffed(&G.deck[G.hand[i]]);
    if (gold) n = line(o, n, "Gilded cards", 3 * gold * (1 + count_tr(SPR_T_CAMEO)));
    for (int i = 0; i < G.deck_n; i++) nines += G.deck[i].rank == 9 && G.deck[i].enh != ENH_STONE;
    for (int i = 0; i < NHANDS; i++) moons += G.moons_seen >> i & 1;
    for (int j = 0; j < G.tr_n; j++) {
        int e = eff(j), a = 0; if (e < 0) continue;
        switch (G.tr[e].id) {
        case SPR_T_COIN: a = 4; break;
        case SPR_T_BOOTS: a = 2 * G.discards; break;
        case SPR_T_WISP: a = nines; break;
        case SPR_T_ORBIT: a = moons; break;
        case SPR_T_FLARE: a = G.tr[e].val; break;
        }
        if (a) n = line(o, n, TRINKET[G.tr[e].id].name, a);
    }
    int plates = count_tr(SPR_T_PLATTER);
    for (int j = G.tr_n - 1; j >= 0; j--) {
        Trinket *q = &G.tr[j]; const char *gone = NULL;
        q->sell = mini(q->sell + plates + (q->id == SPR_T_EGG ? 3 : 0), 200);
        switch (q->id) {
        case SPR_T_JERKY: if ((q->val -= 4) <= 0) gone = "Mystery Jerky eaten"; break;
        case SPR_T_TURTLE: if (--q->val <= 0) gone = "Turtle fell apart"; break;
        case SPR_T_APPLE: if (chance(4)) gone = "Poison Apple rotted"; break;
        case SPR_T_BANANA: if (chance(6)) { gone = "Old Banana rotted"; G.banana = 1; } break;
        case SPR_T_AMBROSIA: if (chance(1000)) gone = "Ambrosia rotted"; break;
        case SPR_T_SHROUD: if (q->val < 2) q->val++; break;
        case SPR_T_FLARE: if (G.blind == 2) q->val += 2; break;
        case SPR_T_PYRE: if (G.blind == 2) q->val = 100; break;
        case SPR_T_ROPE: q->val = 100; break;
        }
        if (gone) { remove_trinket(j); if (n < MAXCASH) n = line(o, n, gone, 0); }
    }
    for (int i = 0; i < n; i++) total += o[i].amount;
    G.money += total;
    G.hand_n = 0; G.disabled = -1; G.in_shop = 1; compact(); roll_wishes();
    return n;
}

int round_lost_saved(void)
{
    if (G.score * 4 < G.goal) return 0;
    for (int i = 0; i < G.tr_n; i++) if (G.tr[i].id == SPR_T_SOUL && i != G.disabled) { remove_trinket(i); return 1; }
    return 0;
}

void next_blind(void)
{
    if (++G.blind <= 2) return;
    G.blind = 0; G.ante++; VS.lap++; lane(3); for (int i = 0; i < G.deck_n; i++) G.deck[i].played = 0;
    pick_boss(); roll_loot();
}

// ------------------------------------------------------------------ shop

static int owned(int kind, int id)
{
    if (count_tr(SPR_T_SHOWMAN)) return 0;
    for (int i = 0; i < 3; i++) if (G.shop[i].kind == kind && G.shop[i].id == id) return 1;
    if (kind == OF_TRINKET) for (int i = 0; i < G.tr_n; i++) if (G.tr[i].id == id) return 1;
    if (kind == OF_CONS) for (int i = 0; i < G.cons_n; i++) if (G.cons[i] == id) return 1;
    return 0;
}
// some trinkets only turn up when they can do something
static int useful(int id)
{
    if (VS.on && (id == SPR_T_CHAMPION || id == SPR_T_CAPE || id == SPR_T_SAINT || id == SPR_T_SOUL)) return 0; // no curses and no dying in versus
    switch (id) {
    case SPR_T_GOLEM: return count_enh(ENH_IRON);
    case SPR_T_GRANITE: return count_enh(ENH_STONE);
    case SPR_T_CAT: return count_enh(ENH_LUCKY);
    case SPR_T_SHARD: return count_enh(ENH_GLASS);
    case SPR_T_TICKET: return count_enh(ENH_GOLD);
    case SPR_T_BANANA: return !G.banana;
    case SPR_T_AMBROSIA: return G.banana;
    }
    return 1;
}
static int random_trinket(int rar) // -1 = roll the rarity too
{
    uint8_t c[SPR_T_COUNT]; int n = 0, roll = rnd_n(100);
    if (rar < 0) rar = roll < 62 ? 0 : roll < 90 ? 1 : 2;
    for (int i = 0; i < SPR_T_COUNT; i++) if (TRINKET[i].rarity == rar && !owned(OF_TRINKET, i) && useful(i)) c[n++] = i;
    return n ? c[rnd_n(n)] : SPR_T_JESTER; // only the 5 legendaries can run out
}
static Offer mk_trinket(int rar)
{
    static const uint8_t extra[] = {0, 2, 3, 5, 5};
    int id = random_trinket(rar), r = rnd_n(has(REL_CLOTH) ? 100 : 300), ed = r < 3 ? ED_HOLLOW : r < 12 ? ED_HAUNTED : r < 27 ? ED_EMBER : r < 45 ? ED_SILVER : 0;
    return (Offer){OF_TRINKET, id, ed, TRINKET[id].cost + extra[ed]};
}
static int cheaper(int c) { if (has(REL_COUPON)) c = c * 3 / 4; return c < 1 ? 1 : c; }
int offer_cost(const Offer *o)
{
    if (((o->kind == OF_CONS && o->id < NHANDS) || (o->kind == OF_PACK && o->id == PK_MOON)) && count_tr(SPR_T_ASTRO)) return 0;
    return cheaper(o->cost);
}
int can_pay(int c) { return !c || G.money - c >= -20 * count_tr(SPR_T_CONTRACT); }
static Offer mk_card(void) { return (Offer){OF_CARD, 0, 0, 2, random_card(45)}; }
static Offer mk_cons(int moon) { int id, tries = 0; do id = moon ? random_moon() : random_spell(); while (owned(OF_CONS, id) && ++tries < 20); return (Offer){OF_CONS, id, 0, 3}; }
static Offer mk_item(void) { int r = rnd_n(100); return r < 66 ? mk_trinket(-1) : r < 82 ? mk_cons(1) : r < 95 ? mk_cons(0) : mk_card(); }
// every slot has its own lane: what a player owns changes how many random numbers one offer takes, and must not change the next offer
static void fill_items(void) { memset(G.shop, 0, sizeof G.shop); for (int i = 0; i < max_shop(); i++) { lane(200 + G.rerolls % 90 * 8 + i); G.shop[i] = mk_item(); } }
void shop_new(void)
{
    static const uint8_t pc[] = {4, 4, 4, 6};
    G.in_shop = 1; G.rerolls = 0; fill_items(); lane(4);
    for (int i = 0; i < 2; i++) { int p = rnd_n(PK_COUNT); G.packs[i] = (Offer){OF_PACK, p, 0, pc[p]}; }
    if (G.relic_ante != G.ante) { // one relic per ante, stays until bought
        G.relic_ante = G.ante; G.relic.kind = OF_NONE;
        int left[REL_COUNT], n = 0;
        for (int i = 0; i < REL_COUNT; i++) if (!has(i)) left[n++] = i;
        lane(5); if (n) G.relic = (Offer){OF_RELIC, left[rnd_n(n)], 0, 10};
    }
}
int reroll_cost(void)
{
    int k = G.rerolls - count_tr(SPR_T_HOOD); if (k < 0) return 0;
    return in(5 + k - 2 * has(REL_HAGGLE), 0, 99);
}
void shop_reroll(void) { G.money -= reroll_cost(); G.rerolls++; grow(SPR_T_FLASH, 2); fill_items(); }
void shop_leave(void)
{
    rules_msg[0] = 0;
    for (int k = count_tr(SPR_T_CHALICE), n = G.cons_n; k > 0 && n && G.cons_n < MAXCONS; k--) { int id = G.cons[rnd_n(n)]; G.cons[G.cons_n++] = id; MSG("The chalice pours: %s", cons_name(id)); }
}

int trinket_start(int id)
{
    switch (id) {
    case SPR_T_FLARE: return 1;
    case SPR_T_TURTLE: return 5;
    case SPR_T_BREW: return 10;
    case SPR_T_JERKY: return 20;
    case SPR_T_SAUSAGE: return 200;
    case SPR_T_CHEESE: case SPR_T_BOOK: case SPR_T_HAT: case SPR_T_MADNESS: case SPR_T_FANG: case SPR_T_WRAITH: case SPR_T_OBELISK: case SPR_T_CAT:
    case SPR_T_PYRE: case SPR_T_SHARD: case SPR_T_ROPE: case SPR_T_CROWN: case SPR_T_YORICK: return 100;
    }
    return 0;
}
const char *gain(const Offer *o)
{
    switch (o->kind) {
    case OF_TRINKET:
        if (G.tr_n >= MAXTR || G.tr_n >= max_trinkets() + (o->ed == ED_HOLLOW)) return "No room for more trinkets";
        G.tr[G.tr_n++] = (Trinket){o->id, o->ed, 0, 0, trinket_start(o->id)}; return NULL;
    case OF_CONS: return add_cons(o->id) ? NULL : "Your pouch is full";
    case OF_CARD: return add_card(o->card) >= 0 ? NULL : "Your deck is full";
    case OF_RELIC: G.relics |= 1 << o->id; if (o->id == REL_TUNNEL && G.ante > 1) G.ante--; return NULL;
    }
    return NULL;
}
const char *buy(Offer *o)
{
    int c = offer_cost(o);
    if (!can_pay(c)) return "Not enough money";
    const char *e = gain(o); if (e) return e;
    G.money -= c; int shelf = o->kind == OF_RELIC && o->id == REL_SHELF; o->kind = OF_NONE;
    if (shelf) G.shop[2] = mk_item();
    return NULL;
}
int pack_open(int p, Offer *o)
{
    int n = p == PK_TRINKET ? 2 : 3; rules_msg[0] = 0; lane(8 + (G.packs[0].kind ? 0 : 1) + (G.packs[1].kind ? 0 : 2));
    for (int i = 0; i < n; i++) for (int tries = 0; tries < 20; tries++) {
        o[i] = p == PK_CARD ? mk_card() : p == PK_MOON ? mk_cons(1) : p == PK_SPELL ? mk_cons(0) : mk_trinket(-1);
        if (p == PK_MOON && !i && has(REL_CHART)) o[i].id = most_played();
        int dup = 0; for (int j = 0; j < i; j++) dup |= p != PK_CARD && o[j].id == o[i].id;
        if (!dup) break;
    }
    for (int k = count_tr(SPR_T_FUMES); k > 0; k--) if (chance(2)) { int id = random_spell(); if (add_cons(id)) MSG("The fumes show you: %s", cons_name(id)); }
    return n;
}
void pack_skip(void) { grow(SPR_T_REFUSAL, 3); }

int sell_value(const Trinket *t) { static const uint8_t ec[] = {0, 1, 1, 2, 2}; return (TRINKET[t->id].cost + 1) / 2 + ec[t->ed] + t->sell; }
static void lift_curse(void)
{
    if (G.blind != 2 || curse_off()) return;
    int live = !G.in_shop, b = G.boss;
    G.boss_off = 1; G.disabled = -1; MSG("The curse of the boss is lifted");
    if (!live) return;
    if (b == B_FIEND) G.goal = blind_goal(G.ante, 2);
    if (b == B_HUNGRY) G.discards = max_discards();
    if (b == B_EXEC) G.hands += max_hands() - 1;
}
void sell_trinket(int i)
{
    Trinket t = G.tr[i]; rules_msg[0] = 0; G.money += sell_value(&t);
    if (t.id == SPR_T_CHAMPION) lift_curse(); // before it leaves: nobody else may have lifted it yet
    remove_trinket(i);
    if (i == G.disabled) G.disabled = -1; else if (i < G.disabled) G.disabled--;
    if (t.id == SPR_T_FIZZ) { G.loot_x2++; MSG("Your next skip pays double"); }
    if (t.id == SPR_T_SHROUD && t.val >= 2 && G.tr_n) {
        Trinket c = G.tr[rnd_n(G.tr_n)]; if (c.ed == ED_HOLLOW) c.ed = 0;
        G.tr[G.tr_n++] = c; MSG("The shroud becomes: %s", TRINKET[c.id].name);
    }
    grow(SPR_T_PYRE, 25);
}
void sell_cons(int slot) { for (int i = slot; i < G.cons_n - 1; i++) G.cons[i] = G.cons[i + 1]; G.cons_n--; G.money++; grow(SPR_T_PYRE, 25); }

void loot_text(int b, char *o, int sz)
{
    switch (G.loot[b]) {
    case LOOT_TRINKET: snprintf(o, sz, "A free uncommon trinket"); break;
    case LOOT_SPELLS: snprintf(o, sz, "Your pouch filled with spells"); break;
    case LOOT_LEVELS: snprintf(o, sz, "%s gains 2 levels", HAND[G.loot_arg[b]].name); break;
    case LOOT_MONEY: snprintf(o, sz, "$%d", 6 + 2 * G.ante); break;
    case LOOT_DOUBLE: snprintf(o, sz, "Your money doubled, up to $25"); break;
    case LOOT_BOSS: snprintf(o, sz, "$4, and a different boss"); break;
    }
}
static void take_loot(int b, char *msg, int sz)
{
    int k = 0;
    switch (G.loot[b]) {
    case LOOT_TRINKET: { Offer o = mk_trinket(1); if (!gain(&o)) { snprintf(msg, sz, "You find: %s", TRINKET[o.id].name); return; } break; }
    case LOOT_SPELLS: while (add_cons(random_spell())) k++; if (k) { snprintf(msg, sz, "You find %d spell%s", k, k > 1 ? "s" : ""); return; } break;
    case LOOT_LEVELS: { int m = G.loot_arg[b]; if (G.level[m] < 90) G.level[m] += 2; snprintf(msg, sz, "%s is now level %d", HAND[m].name, G.level[m]); return; }
    case LOOT_MONEY: k = 6 + 2 * G.ante; G.money += k; snprintf(msg, sz, "You find $%d in the dust", k); return;
    case LOOT_DOUBLE: if (G.money > 0) { k = mini(G.money, 25); G.money += k; snprintf(msg, sz, "Your money grows by $%d", k); return; } break;
    case LOOT_BOSS: G.money += 4; pick_boss(); snprintf(msg, sz, "%s takes over", BOSS[G.boss].name); return;
    }
    G.money += 6; snprintf(msg, sz, "No use for that. You find $6 instead"); // full slots, or no money to double
}
void skip_blind(char *msg, int sz)
{
    int b = G.blind; G.skips++;
    take_loot(b, msg, sz); for (; G.loot_x2 > 0; G.loot_x2--) take_loot(b, msg, sz);
    next_blind();
}

const char *use_cons(int slot, const int *sel, int n)
{
    int id = G.cons[slot], last = G.last_cons;
    if (id < NHANDS) {
        if (G.level[id] < 99) G.level[id]++;
        G.moons_used++; G.moons_seen |= 1 << id; grow(SPR_T_HAT, 10);
    } else {
        const SpellDef *s = &SPELL[id - NHANDS];
        if (s->maxsel) {
            if (!n) return G.in_shop ? "Use this during a round" : "Select cards first";
            if (n > s->maxsel) return "Too many cards selected";
            if (id == S_COPY && n != 2) return "Select exactly 2 cards";
        }
        if ((id == S_SUMMON || id == S_SOUL) && G.tr_n >= max_trinkets()) return "No room for more trinkets";
        if ((id == S_RIFT || id == S_WHEEL || id == S_TITHE) && !G.tr_n) return "You have no trinkets";
        int plain = 0, solid = 0; for (int i = 0; i < G.tr_n; i++) { plain += !G.tr[i].ed; solid += G.tr[i].ed != ED_HOLLOW; }
        if ((id == S_WHEEL && !plain) || (id == S_RIFT && !solid)) return "Your trinkets are all special already";
        if (id == S_DEJA && last < 0) return "You have not used anything yet";
        for (int i = 0; i < n && s->maxsel; i++) {
            Card *c = &G.deck[G.hand[sel[i]]];
            if (id >= S_INK && id <= S_LUCK) c->enh = ENH_INK + id - S_INK;
            else if (id >= S_SPADE && id <= S_DIAMOND) c->suit = id - S_SPADE;
            else if (id == S_UP) c->rank = c->rank == 14 ? 2 : c->rank + 1;
            else if (id == S_BURN) destroy_card(G.hand[sel[i]]);
        }
        if (id == S_BURN) remove_sel(sel, n);
        if (id == S_COPY) G.deck[G.hand[sel[0]]] = G.deck[G.hand[sel[1]]];
        if (id == S_WEALTH) G.money += G.money > 0 ? mini(G.money, 20) : 0;
        if (id == S_SUMMON || id == S_SOUL) { Offer o = mk_trinket(id == S_SOUL ? 3 : -1); gain(&o); }
        if (id == S_TITHE) { int v = 0; for (int i = 0; i < G.tr_n; i++) v += sell_value(&G.tr[i]); G.money += mini(v, 50); }
        G.spells_used++;
    }
    rules_msg[0] = 0; G.last_cons = id;
    for (int i = slot; i < G.cons_n - 1; i++) G.cons[i] = G.cons[i + 1];
    G.cons_n--;
    if (id == S_MOONS) for (int i = 0; i < 2; i++) add_cons(random_moon());
    if (id == S_DEJA) { add_cons(last); G.last_cons = last; MSG("You remember: %s", cons_name(last)); }
    if (id == S_WHEEL || id == S_RIFT) {
        uint8_t c[MAXTR]; int k = 0; for (int i = 0; i < G.tr_n; i++) if (id == S_WHEEL ? !G.tr[i].ed : G.tr[i].ed != ED_HOLLOW) c[k++] = i;
        if (id == S_RIFT) G.hand_loss++;
        if (id == S_WHEEL && !chance(4)) MSG("Nothing happens...");
        else { Trinket *q = &G.tr[c[rnd_n(k)]]; q->ed = id == S_RIFT ? ED_HOLLOW : ED_SILVER + rnd_n(3); MSG("%s is now %s", TRINKET[q->id].name, ED_NAME[q->ed]); }
    }
    return NULL;
}

const char *cons_name(int id) { static char b[32]; if (id >= NHANDS) return SPELL[id - NHANDS].name; snprintf(b, 32, "Moon: %s", HAND[id].name); return b; }
void cons_desc(int id, char *o, int sz)
{
    if (id >= NHANDS) snprintf(o, sz, "%s", SPELL[id - NHANDS].desc);
    else snprintf(o, sz, "Level up %s: +%d Chips, +%d Mult (now level %d)", HAND[id].name, HAND[id].lchips, HAND[id].lmult, G.level[id]);
    if (id == S_DEJA && G.last_cons >= 0) { int n = strlen(o); snprintf(o + n, sz - n, " (%s)", cons_name(G.last_cons)); }
}

// what stands in for the # in a description
static void live_text(const Trinket *t, char *b, int sz)
{
    int k = 0, x = 0; const char *s = NULL; b[0] = 0;
    switch (t->id) {
    case SPR_T_HOLLOW: k = max_trinkets() - G.tr_n; for (int i = 0; i < G.tr_n; i++) k += G.tr[i].id == SPR_T_HOLLOW; snprintf(b, sz, "X%d", k < 1 ? 1 : k); return;
    case SPR_T_LEDGER: k = 5 - t->val % 6; if (k) snprintf(b, sz, "%d to go", k); else snprintf(b, sz, "ready!"); return;
    case SPR_T_SHROUD: if (t->val < 2) snprintf(b, sz, "%d to go", 2 - (int)t->val); else snprintf(b, sz, "ready!"); return;
    case SPR_T_LIST: s = HAND[G.list_type].name; break;
    case SPR_T_TOTEM: s = SUIT_NAME[G.totem_suit]; break;
    case SPR_T_KEEP: s = SUIT_NAME[G.keep_suit]; break;
    case SPR_T_LETTER: s = RANK_NAME[G.letter_rank]; break;
    case SPR_T_IDOL: snprintf(b, sz, "%s of %s", RANK_NAME[G.idol.rank], SUIT_NAME[G.idol.suit]); return;
    case SPR_T_FLARE: case SPR_T_TURTLE: case SPR_T_BREW: k = t->val; break;
    case SPR_T_GOLEM: x = 100 + 20 * count_enh(ENH_IRON); break;
    case SPR_T_SKIPPER: x = 100 + 25 * G.skips; break;
    case SPR_T_GRANITE: k = 25 * count_enh(ENH_STONE); break;
    case SPR_T_EROSION: k = 4 * in(G.start_n - count_deck(), 0, 99); break;
    case SPR_T_FORTUNE: k = G.spells_used; break;
    case SPR_T_MANUAL: k = count_enh(0); break;
    case SPR_T_IRONBOOTS: k = G.money > 0 ? 2 * (G.money / 5) : 0; break;
    case SPR_T_YORICK: k = 23 - t->y; break;
    case SPR_T_ORBIT: for (int i = 0; i < NHANDS; i++) k += G.moons_seen >> i & 1; break;
    case SPR_T_CUTLASS: for (int i = 0; i < G.tr_n; i++) k += &G.tr[i] == t ? 0 : sell_value(&G.tr[i]); break;
    }
    if (s) snprintf(b, sz, "%s", s); else if (x) snprintf(b, sz, "X%d.%02d", x / 100, x % 100); else snprintf(b, sz, "%d", k);
}
void trinket_desc(const Trinket *t, char *o, int sz)
{
    char live[32]; int n = 0, v = t->val; const char *d = TRINKET[t->id].desc;
    live_text(t, live, sizeof live);
    for (; *d && n < sz - 1; d++) if (*d == '#') n += snprintf(o + n, sz - n, "%s", live); else { o[n++] = *d; o[n] = 0; }
    switch (t->id) {
    case SPR_T_CHEESE: case SPR_T_JERKY: case SPR_T_RUNE: case SPR_T_BOX: case SPR_T_HEAD: case SPR_T_CUBE: case SPR_T_KEEP: case SPR_T_TINY: case SPR_T_KNIFE:
    case SPR_T_GOURD: case SPR_T_REFUSAL: case SPR_T_FLASH: case SPR_T_TROUSERS: n += snprintf(o + n, sz - n, " (now +%d)", v); break;
    case SPR_T_BOOK: case SPR_T_HAT: case SPR_T_MADNESS: case SPR_T_FANG: case SPR_T_WRAITH: case SPR_T_OBELISK: case SPR_T_CAT: case SPR_T_PYRE: case SPR_T_SAUSAGE:
    case SPR_T_SHARD: case SPR_T_ROPE: case SPR_T_CROWN: case SPR_T_YORICK: n += snprintf(o + n, sz - n, " (now X%d.%02d)", v / 100, v % 100); break;
    }
    if (t->ed) snprintf(o + n, sz - n, ". %s: %s", ED_NAME[t->ed], ED_DESC[t->ed]);
}
void fmt_num(double v, char *o)
{
    if (v < 1e9) {
        long n = (long)v; char t[16]; int l = sprintf(t, "%ld", n), k = 0;
        for (int i = 0; i < l; i++) { if (i && (l - i) % 3 == 0) o[k++] = ','; o[k++] = t[i]; }
        o[k] = 0; return;
    }
    int e = 0; while (v >= 10) { v /= 10; e++; }
    sprintf(o, "%d.%02de%d", (int)v, (int)(v * 100) % 100, e);
}
