// One check for every trinket, so none can silently do nothing. Included by host.c.
static uint8_t tested[SPR_T_COUNT];
// "Ks*4 5d" = King of spades with enhancement 4, 5 of diamonds
static int cards(const char *s, Card *c)
{
    static const char *R = "??23456789TJQKA", *S = "shcd"; int n = 0;
    while (*s) { if (*s == ' ') { s++; continue; } c[n] = (Card){strchr(R + 2, s[0]) - R, strchr(S, s[1]) - S}; s += 2; if (*s == '*') { c[n].enh = s[1] - '0'; s += 2; } n++; }
    return n;
}
static void own(int id, int val) { G.tr[G.tr_n++] = (Trinket){id, 0, 0, 0, val < 0 ? trinket_start(id) : val}; tested[id] = 1; }
// a quiet round: 5 hands, 3 discards, $10, nothing left to draw
static void table(const char *play, const char *held)
{
    run_new(5, DECK_BLUE, 0); round_start(); G.money = 10; G.idol = (Card){13, SPADE}; G.totem_suit = SPADE; G.keep_suit = HEART; G.letter_rank = 7; G.list_type = H_PAIR;
    G.deck_n = cards(play, G.deck); G.deck_n += cards(held, G.deck + G.deck_n); G.start_n = G.deck_n; G.hand_n = G.deck_n > MAXHAND ? MAXHAND : G.deck_n; G.draw_n = 0; for (int i = 0; i < G.hand_n; i++) G.hand[i] = i;
}
static double go_play(const char *play) { static Card c[8]; int n = cards(play, c), s[5] = {0, 1, 2, 3, 4}; rules_play(s, n); return ev_score; }
static void go_discard(int n) { int s[5] = {0, 1, 2, 3, 4}; rules_discard(s, n); }
static int fails;
#define NEAR(what, got, want) do { double g_ = (got), w_ = (want); if (fabs(g_ - w_) > .6) { printf("FAIL %s: %g, want %g\n", what, g_, w_); fails++; } } while (0)
// SCORE(trinket, counter or -1, played, held, expected)
#define SCORE(id, val, play, held, want) do { table(play, held); own(SPR_T_##id, val); NEAR(#id " " play, go_play(play), want); } while (0)
#define PAIR "KsKd"
#define TWO  "KsKd5s5d"
#define RUN  "2s3d4s5d6s"
#define SAME "2s4s6s8sTs"

static int test_trinkets(void)
{
    fails = 0;
    table(PAIR, ""); NEAR("plain pair", go_play(PAIR), 60);
    // ---- flat bonuses
    SCORE(KEY, -1, PAIR, "", 30 * 6); SCORE(ROS_H, -1, "KhKs", "", 30 * 5); SCORE(ROS_S, -1, PAIR, "", 30 * 5); SCORE(ROS_D, -1, PAIR, "", 30 * 5); SCORE(ROS_C, -1, "KcKs", "", 30 * 5);
    SCORE(BONE, -1, PAIR, "", 30 * 10); SCORE(BONE, -1, "Ks", "", 15); SCORE(CHUNK, -1, "KsKdKc", "", 60 * 15); SCORE(HORN, -1, RUN, "", 150 * 4); SCORE(ORB, -1, SAME, "", 65 * 14);
    SCORE(BLADES, -1, TWO, "", 50 * 12); SCORE(BLADES, -1, PAIR, "", 60); SCORE(WHIP, -1, RUN, "", 50 * 16); SCORE(SHOES, -1, PAIR, "", 80 * 2); SCORE(TRIDENT, -1, "KsKdKc", "", 160 * 3);
    SCORE(GLOVES, -1, TWO, "", 130 * 2); SCORE(GLOVES, -1, "KsKdKc5s5d", "", 160 * 4); SCORE(GRAPES, -1, SAME, "", 145 * 4); SCORE(SLICE, -1, PAIR, "", 30 * 22); SCORE(SLICE, -1, TWO, "", 100);
    SCORE(LANTERN, -1, PAIR, "", 90 * 2); SCORE(PHIAL, -1, "AsAd", "", 72 * 10); SCORE(EVEN, -1, "4s4d", "", 18 * 10); SCORE(ODD, -1, "3s3d", "", 76 * 2); SCORE(BANANA, -1, PAIR, "", 30 * 17);
    SCORE(GRIN, -1, PAIR, "", 30 * 12); SCORE(SNAIL, -1, "2s2d", "", 14 * 18); SCORE(ELVEN, -1, "4s4d", "", 38 * 10); SCORE(ARROW, -1, PAIR, "", 80 * 2); SCORE(CUDGEL, -1, "KcKd", "", 30 * 9);
    SCORE(BERSERK, -1, PAIR, "", 280 * 2); SCORE(STONE, -1, PAIR, "", 120 * 2); SCORE(JESTER, -1, PAIR, "", 30 * 5); SCORE(HOARD, -1, PAIR, "", 50 * 2); SCORE(IRONBOOTS, -1, PAIR, "", 30 * 6);
    SCORE(NOVA, -1, PAIR, "", 30 * 3); SCORE(LOCKET, -1, PAIR, "Qs2d", 30 * 15); SCORE(FIST, -1, PAIR, "3s9d", 30 * 8); SCORE(FIST, -1, PAIR, "Ah", 30 * 24);
    // ---- multipliers
    SCORE(APPLE, -1, PAIR, "", 180); SCORE(AMBROSIA, -1, PAIR, "", 180); SCORE(SKULL, -1, PAIR, "", 240); NEAR("skull money", G.money, 9); SCORE(RING_PAIR, -1, PAIR, "", 120); SCORE(RING_THREE, -1, "KsKdKc", "", 540);
    SCORE(RING_FOUR, -1, "KsKdKcKh", "", 100 * 28); SCORE(RING_STR, -1, RUN, "", 600); SCORE(RING_FLUSH, -1, SAME, "", 520); SCORE(EYE_C, -1, PAIR, "KcKh", 135); SCORE(PORTRAIT, -1, PAIR, "", 120);
    SCORE(SCEPTRE, -1, PAIR, "", 240); SCORE(TOTEM, -1, PAIR, "", 90); SCORE(IDOL, -1, PAIR, "", 120); SCORE(DOUBLE, -1, "KcKd", "", 120); SCORE(DOUBLE, -1, PAIR, "", 60); SCORE(DOUBLE, -1, "KcKc", "", 60);
    SCORE(FLOWERS, -1, "KsKdKcKh", "", 100 * 21); SCORE(FLOWERS, -1, "Ks*6KdKcKd", "", 700); SCORE(FLOWERS, -1, "Ks*6KdKcKh", "", 2100); SCORE(SLATE, -1, PAIR, "2s3c", 180); SCORE(SLATE, -1, PAIR, "2s3h", 60);
    SCORE(HOLLOW, -1, PAIR, "", 300); SCORE(LEDGER, 5, PAIR, "", 240); SCORE(LEDGER, 0, PAIR, "", 60); SCORE(GOLEM, -1, PAIR, "2s*4", 108); SCORE(GRANITE, -1, PAIR, "2s*7", 110);
    // ---- counters that already grew
    SCORE(CHEESE, -1, PAIR, "", 260); NEAR("cheese left", G.tr[0].val, 90); SCORE(CHEESE, 10, PAIR, "", 80); NEAR("cheese eaten", G.tr_n, 0); SCORE(JERKY, -1, PAIR, "", 660); SCORE(RUNE, 0, RUN, "", 260); SCORE(BOOK, 125, PAIR, "", 75);
    SCORE(HAT, 120, PAIR, "", 72); SCORE(HEAD, 0, "4s4d", "", 18 * 4); SCORE(KNIFE, 6, PAIR, "", 240); SCORE(REFUSAL, 6, PAIR, "", 240); SCORE(FLASH, 4, PAIR, "", 180); SCORE(MADNESS, 150, PAIR, "", 90);
    SCORE(WRAITH, 125, PAIR, "", 75); SCORE(CAT, 150, PAIR, "", 90); SCORE(PYRE, 150, PAIR, "", 90); SCORE(SHARD, 175, PAIR, "", 105); SCORE(ROPE, 150, PAIR, "", 90); SCORE(CROWN, 200, PAIR, "", 120);
    SCORE(YORICK, 200, PAIR, "", 120); SCORE(SAUSAGE, -1, PAIR, "", 120); SCORE(BOX, 16, PAIR, "", 92); SCORE(KEEP, 9, PAIR, "", 78);
    // ---- counters that grow with the hand
    SCORE(GOURD, 0, PAIR, "", 90); SCORE(CUBE, 0, "KsKd5s6d", "", 68); SCORE(TROUSERS, 0, TWO, "", 200); SCORE(TINY, 0, "2s2d", "", 60); SCORE(FANG, -1, "Ks*1Kd*1", "", 72); NEAR("fang drains", G.deck[0].enh, 0);
    table(PAIR, ""); own(SPR_T_OBELISK, -1); G.played[H_FLUSH] = 5; NEAR("obelisk", go_play(PAIR), 72); table(PAIR, ""); own(SPR_T_OBELISK, 160); NEAR("obelisk falls", go_play(PAIR), 60);
    table(PAIR, ""); own(SPR_T_STAFF, -1); go_play(PAIR); NEAR("staff", G.deck[0].bonus + G.deck[1].bonus, 10); G.hand_n = 2; G.hand[0] = 0; G.hand[1] = 1; NEAR("staff again", go_play(PAIR), 80);
    // ---- retriggers and rules
    SCORE(MIRROR, -1, PAIR, "", 100); SCORE(RAT, -1, "3s3d", "", 44); SCORE(STAGE, -1, PAIR, "", 100); SCORE(BREW, -1, PAIR, "", 100); NEAR("brew left", G.tr[0].val, 9); SCORE(BREW, 1, PAIR, "", 100); NEAR("brew empty", G.tr_n, 0);
    table(PAIR, ""); own(SPR_T_DUSK, -1); G.hands = 1; NEAR("dusk", go_play(PAIR), 100); SCORE(DUSK, -1, PAIR, "", 60); table(PAIR, ""); own(SPR_T_EYE_M, -1); G.hands = 1; NEAR("evil eye", go_play(PAIR), 180);
    table(PAIR, ""); own(SPR_T_FAN, -1); G.discards = 0; NEAR("fan", go_play(PAIR), 30 * 17); SCORE(CAMEO, -1, PAIR, "2s*4", 135); SCORE(WATER, -1, "KsKd5s", "", 70); SCORE(DECK, -1, "5s9sJsKs", "", (35 + 34) * 4);
    SCORE(HOOK, -1, "2s4d5s7d8s", "", 56 * 4); SCORE(HOOK, -1, "As2d4s5d7s", "", (30 + 29) * 4); SCORE(HOOK, -1, "2s5d6s7d8s", "", 13); SCORE(DYE, -1, "2s4c6s8cTs", "", 65 * 4); table("2s2d", ""); own(SPR_T_FACES, -1); own(SPR_T_LANTERN, -1); NEAR("faces", go_play("2s2d"), 148);
    table(PAIR, ""); own(SPR_T_KEY, -1); own(SPR_T_REFLECT, -1); NEAR("reflect", go_play(PAIR), 300); table(PAIR, ""); own(SPR_T_PHANTOM, -1); own(SPR_T_KEY, -1); NEAR("phantom", go_play(PAIR), 300);
    table(PAIR, ""); own(SPR_T_PHANTOM, -1); own(SPR_T_REFLECT, -1); NEAR("mirrors facing", go_play(PAIR), 60); table(PAIR, ""); own(SPR_T_COLLECTOR, -1); own(SPR_T_MIRROR, -1); NEAR("collector", go_play(PAIR), 150);
    table(PAIR, ""); own(SPR_T_SHARP, -1); G.round_types = 1 << H_PAIR; NEAR("sharp", go_play(PAIR), 180); table(PAIR, ""); own(SPR_T_BUCKLER, -1); G.draw_n = 7; NEAR("buckler", go_play(PAIR), 88);
    table(PAIR, ""); own(SPR_T_EROSION, -1); G.start_n = 5; NEAR("erosion", go_play(PAIR), 30 * 14); table(PAIR, ""); own(SPR_T_FORTUNE, -1); G.spells_used = 3; NEAR("fortune", go_play(PAIR), 150);
    table(PAIR, ""); own(SPR_T_SKIPPER, -1); G.skips = 2; NEAR("skipper", go_play(PAIR), 90); table(PAIR, ""); own(SPR_T_CUTLASS, -1); own(SPR_T_KEY, -1); NEAR("cutlass", go_play(PAIR), 240);
    table(PAIR, "2s*12s*12s*12s*12s*12s*12s*12s*12s*12s*12s*12s*12s*12s*12s*1"); own(SPR_T_MANUAL, -1); NEAR("manual 15", go_play(PAIR), 60); table(PAIR, "2s*12s*12s*12s*12s*12s*12s*12s*12s*12s*12s*12s*12s*12s*12s*12s*1"); own(SPR_T_MANUAL, -1); G.hand_n = 2; NEAR("manual 16", go_play(PAIR), 180);
    // ---- chances: with enough clovers they always happen
    #define LUCKY(n) for (int i = 0; i < n; i++) own(SPR_T_CLOVER, -1)
    table("KhKd", ""); own(SPR_T_DROP, -1); LUCKY(1); NEAR("drop", go_play("KhKd"), 90); table(PAIR, ""); own(SPR_T_MASK, -1); LUCKY(1); go_play(PAIR); NEAR("mask", G.money, 12); table(PAIR, "Qs"); own(SPR_T_CREST, -1); LUCKY(1); go_play(PAIR); NEAR("crest", G.money, 11);
    table("8s8d", ""); own(SPR_T_SPIDER, -1); LUCKY(2); go_play("8s8d"); NEAR("spider", G.cons_n, 2); table(PAIR, ""); own(SPR_T_STARORB, -1); LUCKY(2); NEAR("starlight", go_play(PAIR), 135);
    table("Ks*8Kd", ""); LUCKY(4); own(SPR_T_CAT, -1); NEAR("lucky card", go_play("Ks*8Kd"), 30 * 22 * 1.25); NEAR("lucky money", G.money, 30); table("Ks*3", ""); LUCKY(2); own(SPR_T_SHARD, -1); own(SPR_T_BOOK, -1); own(SPR_T_CROWN, -1); go_play("Ks*3"); NEAR("shatter", G.tr[2].val, 175); NEAR("shatter book", G.tr[3].val, 125); NEAR("face destroyed", G.tr[4].val, 200);
    { int lo = 99, hi = -1; for (int i = 0; i < 400; i++) { table(PAIR, ""); G.rng = i * 7919 + 1; own(SPR_T_FICKLE, -1); int m = go_play(PAIR) / 30 - 2; if (m < lo) lo = m; if (m > hi) hi = m; } NEAR("fickle low", lo, 0); NEAR("fickle high", hi, 23); }
    // ---- money, spells and cards from playing
    table(PAIR, ""); own(SPR_T_GEM, -1); go_play(PAIR); NEAR("gem", G.money, 11); table("Ks*5Kd", ""); own(SPR_T_TICKET, -1); go_play("Ks*5Kd"); NEAR("ticket", G.money, 14); table(PAIR, ""); own(SPR_T_LIST, -1); go_play(PAIR); NEAR("list", G.money, 14);
    table("TsJdQsKdAs", ""); own(SPR_T_PASSAGE, -1); go_play("TsJdQsKdAs"); NEAR("passage", G.cons_n, 1); table(RUN, ""); own(SPR_T_PASSAGE, -1); go_play(RUN); NEAR("passage without ace", G.cons_n, 0); table("2s3s4s5s6s", ""); own(SPR_T_SEANCE, -1); go_play("2s3s4s5s6s"); NEAR("seance", G.cons_n, 2);
    table(PAIR, ""); own(SPR_T_BREAD, -1); go_play(PAIR); NEAR("bread rich", G.cons_n, 0); table(PAIR, ""); own(SPR_T_BREAD, -1); G.money = 4; go_play(PAIR); NEAR("bread poor", G.cons_n, 1);
    table(PAIR, ""); own(SPR_T_GILDING, -1); go_play(PAIR); NEAR("gilding", G.deck[0].enh == ENH_GOLD && G.deck[1].enh == ENH_GOLD, 1);
    table("6s", "2d"); own(SPR_T_THIRDEYE, -1); go_play("6s"); NEAR("third eye", G.cons_n == 1 && !G.deck[0].rank, 1); table("6s", "2d"); own(SPR_T_BLOOD, -1); own(SPR_T_WRAITH, -1); go_play("6s"); NEAR("twin blood", G.deck_n == 3 && G.deck[2].rank == 6 && G.hand_n == 2, 1); NEAR("wraith", G.tr[1].val, 125);
    table("6s", "2d"); own(SPR_T_SCYTHE, -1); go_play("6s"); NEAR("scythe", !G.deck[0].rank && G.money == 13, 1);
    // ---- discards
    table("KsQdJs7d7s", "2s"); own(SPR_T_FACELESS, -1); own(SPR_T_LETTER, -1); own(SPR_T_ROPE, -1); own(SPR_T_BOX, -1); own(SPR_T_GOURD, 3); own(SPR_T_SAUSAGE, -1); own(SPR_T_YORICK, -1); own(SPR_T_OFFERING, -1); G.tr[6].y = 20; go_discard(5);
    NEAR("faceless and letter", G.money, 25); NEAR("rope", G.tr[2].val, 150); NEAR("coffin", G.tr[3].val, 40); NEAR("gourd", G.tr[4].val, 2); NEAR("sausage", G.tr[5].val, 195); NEAR("yorick", G.tr[6].val * 10 + G.tr[6].y, 2002); NEAR("offering", G.level[H_PAIR], 2);
    table("Kh2h7s", ""); own(SPR_T_KEEP, 0); own(SPR_T_SAUSAGE, 102); go_discard(3); NEAR("keep", G.tr[0].val, 6); NEAR("sausage gone", G.tr_n, 1);
    // ---- when a fight starts
    #define FIGHT(id, val) run_new(9, DECK_BLUE, 0); own(SPR_T_##id, val)
    FIGHT(KNIFE, 0); own(SPR_T_KEY, -1); own(SPR_T_BONE, -1); round_start(); NEAR("knife", G.tr[0].val * 10 + G.tr_n, 42); FIGHT(PILLAR, -1); own(SPR_T_WRAITH, -1); round_start(); NEAR("pillar", G.deck_n == 53 && G.deck[52].enh == ENH_STONE && G.tr[1].val == 125, 1);
    FIGHT(MADNESS, -1); own(SPR_T_KEY, -1); round_start(); NEAR("madness", G.tr[0].val * 10 + G.tr_n, 1501); FIGHT(MADNESS, -1); own(SPR_T_KEY, -1); G.blind = 2; round_start(); NEAR("madness boss", G.tr_n, 2);
    FIGHT(ROBBERS, -1); round_start(); NEAR("robbers", G.tr_n == 3 && !TRINKET[G.tr[1].id].rarity && !TRINKET[G.tr[2].id].rarity, 1); FIGHT(TAROT, -1); round_start(); NEAR("tarot", G.cons_n, 1);
    FIGHT(DECREE, -1); round_start(); draw_card(); NEAR("decree", G.deck_n == 53 && G.hand[0] == 52 && G.deck[52].enh > 0, 1); FIGHT(CLOAK, -1); round_start(); NEAR("cloak", G.hands * 10 + G.discards, 80);
    FIGHT(CRYSTAL, -1); NEAR("crystal", hand_size(), 10); FIGHT(FINGER, -1); NEAR("finger", hand_size(), 9); FIGHT(PLUME, -1); NEAR("plume", hand_size() * 10 + max_hands(), 104); FIGHT(ACROBAT, -1); NEAR("slippers", hand_size() * 10 + max_discards(), 76); FIGHT(BERSERK, -1); NEAR("berserk", hand_size(), 6);
    FIGHT(TURTLE, -1); NEAR("turtle", hand_size(), 13); FIGHT(LAMP, -1); NEAR("lamp", max_hands(), 6); FIGHT(FLASK, -1); NEAR("flask", max_discards(), 5); FIGHT(WINE, -1); NEAR("wine", max_discards(), 4);
    // ---- when a round ends (with $0, so no interest: $3 for the blind and $5 for unused hands)
    CashLine cl[MAXCASH];
    #define END(id, v) FIGHT(id, v); round_start(); G.money = 0; G.tr[0].val = v < 0 ? trinket_start(SPR_T_##id) : v
    END(COIN, -1); round_cashout(cl); NEAR("coin", G.money, 12); END(BOOTS, -1); round_cashout(cl); NEAR("boots", G.money, 14); END(WISP, -1); round_cashout(cl); NEAR("wisp", G.money, 12); END(ORBIT, -1); G.moons_seen = 7; round_cashout(cl); NEAR("orbit", G.money, 11);
    END(FLARE, -1); G.blind = 2; round_cashout(cl); NEAR("flare", G.money * 10 + G.tr[0].val, 113); END(MOONSTONE, -1); G.money = 25; round_cashout(cl); NEAR("moonstone", G.money, 43); END(EGG, -1); round_cashout(cl); NEAR("egg", G.tr[0].sell, 3); END(PLATTER, -1); own(SPR_T_KEY, -1); round_cashout(cl); NEAR("plate", G.tr[0].sell + G.tr[1].sell, 2);
    END(TURTLE, 1); round_cashout(cl); NEAR("turtle gone", G.tr_n, 0); END(JERKY, 4); round_cashout(cl); NEAR("jerky gone", G.tr_n, 0); END(PYRE, 200); G.blind = 2; round_cashout(cl); NEAR("pyre", G.tr[0].val, 100); END(BANANA, -1); LUCKY(3); round_cashout(cl); NEAR("banana", G.tr_n * 10 + G.banana, 31); END(APPLE, -1); LUCKY(2); round_cashout(cl); NEAR("apple", G.tr_n, 2);
    { run_new(9, 0, 0); static const uint8_t many[] = {SPR_T_COIN, SPR_T_BOOTS, SPR_T_WISP, SPR_T_FLARE, SPR_T_PHANTOM, SPR_T_COIN, SPR_T_BOOTS, SPR_T_WISP, SPR_T_FLARE, SPR_T_COIN, SPR_T_COIN, SPR_T_COIN}; for (int i = 0; i < 12; i++) own(many[i], -1); round_start(); G.money = 20; int n = round_cashout(cl), t = 0; for (int i = 0; i < n; i++) t += cl[i].amount; NEAR("long list", G.money - 20, t); NEAR("lines", n, MAXCASH); }
    table(PAIR, ""); own(SPR_T_SOUL, -1); G.goal = 100; G.score = 30; NEAR("soul", round_lost_saved(), 1); table(PAIR, ""); own(SPR_T_SOUL, -1); G.goal = 100; G.score = 20; NEAR("soul too low", round_lost_saved(), 0);
    // ---- shop and selling
    Offer po[3]; char m[96];
    FIGHT(HOOD, -1); shop_new(); NEAR("hood", reroll_cost(), 0); own(SPR_T_FLASH, -1); shop_reroll(); NEAR("hood used", reroll_cost(), 5); NEAR("flash", G.tr[1].val, 2); FIGHT(CONTRACT, -1); G.money = 0; NEAR("contract", can_pay(20) * 10 + can_pay(21), 10);
    FIGHT(ASTRO, -1); { Offer a = {OF_CONS, 2, 0, 3}, b = {OF_PACK, PK_MOON, 0, 4}, c = {OF_CONS, S_INK, 0, 3}; NEAR("astro", offer_cost(&a) + offer_cost(&b) + offer_cost(&c), 3); }
    FIGHT(FUMES, -1); LUCKY(1); pack_open(PK_CARD, po); NEAR("fumes", G.cons_n, 1); FIGHT(REFUSAL, -1); pack_skip(); NEAR("refusal", G.tr[0].val, 3); FIGHT(CHALICE, -1); G.cons_n = 2; G.cons[0] = G.cons[1] = S_UP; shop_leave(); NEAR("chalice", G.cons_n == 3 && G.cons[2] == S_UP, 1);
    { int dup = 0; FIGHT(SHOWMAN, -1); for (int i = 0; i < 3000 && !dup; i++) { shop_new(); for (int k = 0; k < 2; k++) dup |= G.shop[k].kind == OF_TRINKET && G.shop[k].id == SPR_T_SHOWMAN; } NEAR("showman", dup, 1); dup = 0; FIGHT(KEY, -1); for (int i = 0; i < 3000 && !dup; i++) { shop_new(); for (int k = 0; k < 2; k++) dup |= G.shop[k].kind == OF_TRINKET && G.shop[k].id == SPR_T_KEY; } NEAR("no repeats", dup, 0); }
    FIGHT(FIZZ, -1); G.loot[0] = LOOT_MONEY; G.money = 0; sell_trinket(0); G.money = 0; skip_blind(m, 96); NEAR("fizz", G.money * 10 + G.loot_x2, 160); FIGHT(PYRE, -1); own(SPR_T_KEY, -1); sell_trinket(1); G.cons_n = 1; sell_cons(0); NEAR("pyre fed", G.tr[0].val, 150);
    FIGHT(SHROUD, 2); own(SPR_T_KEY, -1); sell_trinket(0); NEAR("shroud", G.tr_n == 2 && G.tr[1].id == SPR_T_KEY, 1); FIGHT(SHROUD, 1); own(SPR_T_KEY, -1); sell_trinket(0); NEAR("shroud early", G.tr_n, 1);
    // ---- bosses
    #define BOSSF(b) table("KhKd", ""); G.blind = 2; G.boss = SPR_B_##b
    BOSSF(HELLION); NEAR("hellion", go_play("KhKd"), 40); BOSSF(HELLION); own(SPR_T_SAINT, -1); NEAR("saint", go_play("KhKd"), 60); BOSSF(HELLION); own(SPR_T_CHAMPION, -1); sell_trinket(0); NEAR("champion", go_play("KhKd"), 60);
    BOSSF(IMP); own(SPR_T_CAPE, -1); go_play("KhKd"); NEAR("cape", G.money, 16); BOSSF(LICH); G.level[H_PAIR] = 3; go_play("KhKd"); NEAR("lich", G.level[H_PAIR], 2); BOSSF(TOLL); go_play("KhKd"); NEAR("toll", G.money, 0); BOSSF(TOLL); G.played[0] = 3; go_play("KhKd"); NEAR("toll spared", G.money, 10);
    BOSSF(REVENANT); NEAR("revenant", go_play("KhKd"), 60); G.hand_n = 2; G.hand[0] = 0; G.hand[1] = 1; NEAR("revenant again", go_play("KhKd"), 20); { int s1[] = {0}, s2[] = {0, 1}; BOSSF(MOUTH); G.round_types = 1 << H_PAIR; NEAR("glutton", !!play_error(s1, 1) * 10 + !!play_error(s2, 2), 10); }
    run_new(9, 0, 0); G.blind = 2; G.boss = SPR_B_SERPENT; round_start(); while (draw_card() >= 0) {} NEAR("serpent deal", G.hand_n, 8); go_discard(5); while (draw_card() >= 0) {} NEAR("serpent draw", G.hand_n, 6); go_discard(1); while (draw_card() >= 0) {} NEAR("serpent grows", G.hand_n, 8);
    BOSSF(SHROUD); NEAR("shrouded", face_down(&G.deck[0]), 1);
    // ---- decks, stakes, spells, editions
    run_new(9, DECK_SCALES, 0); NEAR("scales goal", blind_goal(1, 0), 600); G.deck_n = cards(PAIR, G.deck); G.hand_n = 2; G.hand[1] = 1; NEAR("scales", go_play(PAIR), 256); run_new(9, 0, 4); NEAR("stake", blind_goal(1, 0) + blind_reward(0) + max_discards(), 303); NEAR("stake later", blind_goal(6, 0), 28800); run_new(9, DECK_PAINTED, 0); { int red = 0; for (int i = 0; i < 52; i++) red += G.deck[i].suit == HEART; NEAR("painted", red, 26); } run_new(9, DECK_WITCH, 0); NEAR("witch", G.cons_n * 10 + max_cons(), 23);
    SCORE(KEY, -1, "Ks*7", "", 55 * 5); table("2s*7KdKs", ""); NEAR("stone rides along", go_play("2s*7KdKs"), 160);
    FIGHT(KEY, -1); G.cons_n = 1; G.cons[0] = S_RIFT; use_cons(0, 0, 0); NEAR("hollow candle", (G.tr[0].ed == ED_HOLLOW) * 100 + max_trinkets() * 10 + hand_size(), 167); G.cons_n = 1; G.cons[0] = S_SOUL; use_cons(0, 0, 0); NEAR("nameless soul", TRINKET[G.tr[1].id].rarity, 3); G.cons_n = 1; G.cons[0] = S_DEJA; use_cons(0, 0, 0); NEAR("memory", G.cons[0], S_SOUL);
    FIGHT(KEY, -1); own(SPR_T_HAT, -1); LUCKY(2); G.cons_n = 1; G.cons[0] = S_WHEEL; use_cons(0, 0, 0); { int e = 0; for (int i = 0; i < 4; i++) e += G.tr[i].ed > 0 && G.tr[i].ed < ED_HOLLOW; NEAR("enchanted stone", e, 1); } G.cons_n = 1; G.cons[0] = 1; use_cons(0, 0, 0); NEAR("moon hat", G.tr[1].val, 110); int was = G.money; G.cons_n = 1; G.cons[0] = S_TITHE; use_cons(0, 0, 0); NEAR("body count", G.money > was + 8, 1);
    for (int i = 0; i < SPR_T_COUNT; i++) if (!tested[i]) { printf("FAIL %s has no test\n", TRINKET[i].name); fails++; }
    printf("trinkets: %s (%d)\n", fails ? "FAILED" : "ok", SPR_T_COUNT); return fails;
}

// every text has to fit the box it is shown in
static int test_text(void)
{
    char d[256]; int bad = 0, over = 0; run_new(3, 0, 0); G.list_type = H_THREE; G.idol = (Card){12, DIAMOND}; G.totem_suit = G.keep_suit = DIAMOND; G.letter_rank = 12; G.skips = 9; G.last_cons = H_THREE;
    #define FIT(what, w, lines, s) do { int n_ = g_text_wrap_lines(w, s); if (n_ > (lines)) { printf("FAIL too long (%d of %d lines): %s: %s\n", n_, lines, what, s); bad++; } } while (0)
    for (int i = 0; i < SPR_T_COUNT; i++) for (int e = 0; e < 5; e++) {
        int v = trinket_start(i); Offer o = {OF_TRINKET, i, e, 5}; char nm[40]; offer_text(&o, nm, d); FIT("shop", 182, 3, d);
        Trinket t = {i, e, 0, 0, v >= 100 ? 1275 : v ? v : 188}; trinket_desc(&t, d, 200); if (strlen(d) > 195) bad++, printf("FAIL cut off: %s\n", d);
        FIT("overlay", 236, 3, d); collection_text(&t, d); FIT("collection", 236, 3, d);
        if (g_textw(TRINKET[i].name, 1) + g_textw(RARITY[TRINKET[i].rarity], 1) > 178) { printf("FAIL name too wide: %s\n", TRINKET[i].name); bad++; }
        const char *q = strstr(TRINKET[i].desc, "#"); over += q != NULL;
    }
    for (int i = 0; i < CONS_COUNT; i++) { cons_desc(i, d, 200); FIT("spell", 190, 2, d); FIT("spell top", 158, 3, d); }
    for (int i = 0; i < SPR_B_COUNT; i++) { FIT("boss", 158, 2, BOSS[i].desc); if (g_textw(BOSS[i].name, 1) > 70) { printf("FAIL boss name too wide: %s\n", BOSS[i].name); bad++; } }
    for (int i = 0; i < REL_COUNT; i++) { FIT("relic", 182, 3, RELIC[i][1]); if (g_textw(RELIC[i][0], 1) > 78) { printf("FAIL relic name too wide: %s\n", RELIC[i][0]); bad++; } }
    for (int i = 0; i < DECK_COUNT; i++) FIT("deck", 138, 2, DECKS[i][1]);
    for (int i = 0; i < STAKES; i++) FIT("stake", 140, 1, STAKE[i][1]);
    for (int k = 0; k < LOOT_COUNT; k++) for (int h = 0; h < NHANDS; h++) { G.loot[0] = k; G.loot_arg[0] = h; loot_text(0, d, 200); FIT("loot", 158, 2, d); }
    for (int e = 1; e < ENH_COUNT; e++) if (g_textw(ENH_DESC[e], 1) > 190) { printf("FAIL %s\n", ENH_DESC[e]); bad++; }
    printf("texts: %s (%d live)\n", bad ? "FAILED" : "ok", over / 5); return bad;
}
