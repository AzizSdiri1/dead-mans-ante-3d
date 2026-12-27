// Game rules: no drawing, no platform code. The UI replays the event list that rules_play() makes.
#pragma once
#include <stdint.h>
#include "assets.h"

enum { MAXDECK = 160, MAXHAND = 16, MAXTR = 12, MAXCONS = 6, MAXEV = 500, NHANDS = 12 };
enum { SPADE, HEART, CLUB, DIAMOND };
enum { ENH_NONE, ENH_INK, ENH_FIRE, ENH_GLASS, ENH_IRON, ENH_GOLD, ENH_PRISM, ENH_STONE, ENH_LUCKY, ENH_COUNT };
enum { ED_NONE, ED_SILVER, ED_EMBER, ED_HAUNTED, ED_HOLLOW };
enum { H_HIGH, H_PAIR, H_TWOPAIR, H_THREE, H_STRAIGHT, H_FLUSH, H_FULL, H_FOUR, H_SFLUSH, H_FIVE, H_FLUSHHOUSE, H_FLUSHFIVE };
// consumables: 0..11 are moons, then spells. The first ones match the ENH_ and suit order, the last two are rare.
enum { S_INK = NHANDS, S_FIRE, S_GLASS, S_IRON, S_GOLD, S_PRISM, S_STONE, S_LUCK, S_SPADE, S_HEART, S_CLUB, S_DIAMOND, S_UP, S_BURN, S_COPY,
       S_WEALTH, S_SUMMON, S_MOONS, S_WHEEL, S_TITHE, S_DEJA, S_RIFT, S_SOUL, CONS_COUNT };
enum { REL_SHELF, REL_HAGGLE, REL_HAND, REL_DISCARD, REL_FINGERS, REL_CASE, REL_POUCH, REL_COUPON, REL_VAULT, REL_CLOTH, REL_CHART, REL_TUNNEL, REL_COUNT };
enum { DECK_RED, DECK_BLUE, DECK_GOLD, DECK_HOLLOW, DECK_VOID, DECK_PAINTED, DECK_WITCH, DECK_CROOKED, DECK_SCALES, DECK_COUNT };
enum { PK_CARD, PK_MOON, PK_SPELL, PK_TRINKET, PK_COUNT };
enum { OF_NONE, OF_TRINKET, OF_CONS, OF_CARD, OF_PACK, OF_RELIC };
enum { LOOT_TRINKET, LOOT_SPELLS, LOOT_LEVELS, LOOT_MONEY, LOOT_DOUBLE, LOOT_BOSS, LOOT_COUNT };
enum { STAKES = 5 };

typedef struct { uint8_t rank, suit, enh, bonus, played; } Card; // rank 2..14, 0 = destroyed; bonus = extra chips; played = this ante
typedef struct { uint8_t id, ed, sell, y; int32_t val; } Trinket; // sell = extra sell value, y = a second counter
typedef struct { uint8_t kind, id, ed, cost; Card card; } Offer;

typedef struct {
    uint32_t magic, rng;
    Card deck[MAXDECK]; int deck_n, deck_id, stake, start_n;
    uint8_t draw[MAXDECK], hand[MAXHAND]; int draw_n, hand_n, draw_left;
    Trinket tr[MAXTR]; int tr_n;
    uint8_t cons[MAXCONS]; int cons_n;
    uint8_t level[NHANDS]; uint16_t played[NHANDS]; uint16_t round_types, moons_seen;
    int money, ante, blind, hands, discards, relics, boss, boss_off, moons_used, spells_used, skips, disabled, last_cons;
    int loot[2], loot_arg[2], loot_x2, banana, hand_loss;
    int totem_suit, keep_suit, letter_rank, list_type; Card idol; // what the "changes every round" trinkets want
    uint32_t bosses_used;
    double goal, score, best;
    int best_type, rerolls, relic_ante, hands_played, discards_used, endless;
    Offer shop[3], packs[2], relic;
    int in_shop, resume;
    uint32_t sum;
} Run;

typedef struct { const char *name, *desc; uint8_t rarity, cost; } TrinketDef;
typedef struct { const char *name, *desc; uint8_t spr, minante; } BossDef;
typedef struct { const char *name, *desc; uint8_t spr, maxsel; } SpellDef;
typedef struct { const char *name; int chips, mult, lchips, lmult; } HandDef;

enum { EV_BASE, EV_CARD, EV_HELD, EV_TRINKET, EV_BREAK, EV_TOTAL };
typedef struct { uint8_t type, who, snd; char text[16]; uint16_t col; double chips, mult; } Event;

// Versus: two players, one seed. Every third blind from ante `from` on is a duel instead of a boss.
enum { VR_WON, VR_FAILED, VR_DUEL_WON, VR_DUEL_LOST, VR_DUEL_TIE };
typedef struct { int on, from, lap, result, lost; uint32_t seed; } Versus; // lap counts antes and never goes back; result: how the last round ended; lost: lives gone so far
extern Versus VS;
int duel(void);              // is the current blind a duel?
extern Run G;
extern const TrinketDef TRINKET[]; extern const BossDef BOSS[]; extern const SpellDef SPELL[]; extern const HandDef HAND[];
extern const char *const RELIC[][2], *const DECKS[][2], *const STAKE[][2], *const ENH_NAME[], *const ENH_DESC[], *const ED_NAME[], *const ED_DESC[], *const PACK[][2],
    *const RARITY[], *const RANK_NAME[], *const SUIT_NAME[];
extern Event EV[]; extern int EV_N;
extern double ev_score;      // score of the last hand played
extern int ev_type;
extern char rules_msg[64];   // what trinkets did outside of scoring; every call below that can set it clears it first

int rnd_n(int n), card_chips(int rank);
void run_new(uint32_t seed, int deck, int stake);
int eval_hand(const Card *c, int n, int *mask);
void hand_value(int type, double *chips, double *mult);
double blind_goal(int ante, int blind);
int blind_reward(int blind);
void pick_boss(void);
void round_start(void);
int hand_size(void), max_hands(void), max_discards(void), max_trinkets(void), max_cons(void), max_shop(void);
int draw_card(void);                         // returns hand slot or -1
int debuffed(const Card *c);
int face_down(const Card *c);                // the Shrouded One hides face cards
int boss_curse(void);                        // is the current boss's rule in force?
int curse_off(void);                         // a trinket has lifted it
const char *play_error(const int *sel, int n); // why this hand can't be played, or NULL
void rules_play(const int *sel, int n);      // fills EV, removes cards from the hand
void rules_discard(const int *sel, int n);
int boss_hook(void);                         // ghoul: discards 2 cards; returns how many
void sort_hand(int by_suit);
enum { MAXCASH = 8 };
typedef struct { char what[28]; int amount; } CashLine;
int round_cashout(CashLine *out);            // applies end-of-round effects, fills up to MAXCASH lines
int round_lost_saved(void);                  // Lost Soul
void next_blind(void);
void loot_text(int blind, char *out, int sz);
void skip_blind(char *msg, int sz);
void shop_new(void), shop_reroll(void), shop_leave(void); int reroll_cost(void);
int offer_cost(const Offer *o), can_pay(int cost);
const char *buy(Offer *o);                   // NULL = ok, else reason (packs: caller opens)
const char *gain(const Offer *o);            // adds without paying
int pack_open(int pack, Offer *out);         // returns how many things are inside
void pack_skip(void);
int sell_value(const Trinket *t);
void sell_trinket(int i), sell_cons(int i);
int trinket_start(int id);                   // the counter a new trinket begins with
const char *use_cons(int slot, const int *sel, int n);
void trinket_desc(const Trinket *t, char *out, int sz);
void cons_desc(int id, char *out, int sz);
const char *cons_name(int id);
void fmt_num(double v, char *out);
