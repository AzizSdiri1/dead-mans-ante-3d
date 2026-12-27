// Online versus: included by game.c. The rules of the match, the lobby and its screens. The network itself is net.c.
//
// There are no "events" on the wire. Each console keeps repeating its whole public state (Peer below), so a lost packet changes nothing:
// the next one says it all again. Both sides work out the winner of a duel from the same final numbers, so they always agree.
enum { VG_LOBBY, VG_PLAY, VG_OVER };
enum { O_LIVES, O_FROM, O_FAIL, O_DECK, O_STAKE, O_COUNT };
enum { VERSION = 1, GAME_ID = 1, AWAY_MS = 6000, CLAIM_MS = 30000 };
typedef struct __attribute__((packed)) {
    uint8_t ver, stage, match, face; uint16_t seq;
    uint8_t lives, lap, blind, scr, ready, fight, hands; double score;          // ready, fight: the lap whose duel I wait for / am in
    uint8_t last, last_hands; double last_score;                                // how my latest duel ended
    uint32_t seed; uint8_t opt[O_COUNT];                                        // the host's word counts
    uint8_t ante, tr_n, tr[MAXTR], ed[MAXTR]; int16_t money; double best; uint8_t best_type;
    uint8_t taunt, taunt_n; char name[11];
} Peer;
static Peer me, him;
static struct { int host, his_lives, out, taunt_wait, won, claim; uint32_t heard, sent; int dirty; uint32_t shown; } vs; // out: the duel's result once it is known
static char kb[48]; static int kb_mode, kb_low, kb_ap, face_choice, vs_wins, vs_losses, want_mode, net_shown;
enum { KB_HOST, KB_CODE, KB_WEP };
static const uint8_t FACES[] = {SPR_B_SKEL, SPR_B_WIGHT, SPR_B_GHOUL, SPR_B_HELLION, SPR_B_MUMMY, SPR_B_VAMPIRE, SPR_B_FIEND, SPR_B_LICH, SPR_B_IMP, SPR_B_SERPENT, SPR_B_REVENANT, SPR_B_REAPER};
enum { NFACES = sizeof FACES };

static int away_ms(void) { return net_ms() - vs.heard; }
static int is_away(void) { return !(room_mask() >> (1 - room_slot()) & 1) || away_ms() > AWAY_MS; }
static int in_match(void) { return him.ver && him.match == me.match; }
static const char *his_name(void) { return him.ver && him.name[0] ? him.name : "Rival"; }

// ---- settings on the card
static void vs_load(void)
{
    char b[160]; int n = plat_file_load("/ds-online.cfg", b, sizeof b - 1); b[n > 0 ? n : 0] = 0; net_cfg_read(b);
    n = plat_file_load("/dead-mans-ante.net", b, sizeof b - 1); b[n > 0 ? n : 0] = 0; if (n <= 0) face_choice = frame; sscanf(b, "%d %d %d", &face_choice, &vs_wins, &vs_losses); face_choice = (unsigned)face_choice % NFACES;
}
static void cfg_store(void) { char b[160]; plat_file_save("/ds-online.cfg", b, net_cfg_write(b)); }
static void vs_store(void) { char b[48]; plat_file_save("/dead-mans-ante.net", b, sprintf(b, "%d %d %d\n", face_choice, vs_wins, vs_losses)); }

// ---- the match
static void vs_send(void) { me.seq++; room_send(&me, sizeof me); vs.sent = net_ms(); vs.dirty = 0; }
static void vs_leave(void)
{
    if (room_state() == RM_IN) { me.lives = 0; if (me.stage == VG_PLAY) me.stage = VG_OVER; for (int i = 0; i < 4; i++) vs_send(); }
    room_close(); VS.on = 0; memset(&him, 0, sizeof him);
}
static void vs_begin(const uint8_t *opt, uint32_t seed, int match)
{
    memcpy(me.opt, opt, O_COUNT); me.seed = seed; me.match = match; me.stage = VG_PLAY; me.lives = vs.his_lives = opt[O_LIVES]; me.lap = 1; me.ready = me.fight = me.last = 0; me.score = me.last_score = 0; vs.out = -1; vs.won = 0; vs.claim = 0;
    VS = (Versus){1, opt[O_FROM], 1, 0, 0, seed}; run_new(seed, opt[O_DECK], opt[O_STAKE]); G.endless = 1; vmoney = G.money; sync_view(); enter_blind(); vs.dirty = 1; plat_sfx(SFX_SHUFFLE, 80);
}
static void vs_finish(int won) // 1 won, 0 lost, 2 nobody
{
    if (me.stage == VG_OVER) return;
    me.stage = VG_OVER; vs.won = won; if (won == 1) vs_wins++; if (!won) vs_losses++;
    vs_store(); go(SC_VSOVER); timer = 40; vs.dirty = 1; plat_sfx(won ? SFX_COINS : SFX_DICE, won ? 100 : 60);
}
// his numbers in the duel I am in: the final ones if he is through, else the live ones
static void his_duel(double *s, int *h)
{
    *s = 0; *h = 99; if (!in_match() || !me.fight) return; // 99: has not begun
    if (him.last == me.fight) { *s = him.last_score; *h = him.last_hands; } else if (him.fight == me.fight) { *s = him.score; *h = him.hands; }
}
static int duel_result(void) // -1 while it is still open
{
    double s; int h; his_duel(&s, &h);
    if (vs.claim) return VR_DUEL_WON;
    if (!me.hands && me.score < s) return VR_DUEL_LOST;
    if (!h && s < me.score) return VR_DUEL_WON;
    return !me.hands && !h ? VR_DUEL_TIE : -1;
}
static void lose_life(void) { if (me.lives) me.lives--; VS.lost++; }
static void vs_duel_over(int res)
{
    vs.out = VS.result = res; me.last = me.fight; me.last_score = me.score; me.last_hands = me.hands; me.fight = 0;
    if (res == VR_DUEL_LOST) lose_life();
    if (res == VR_DUEL_WON && vs.his_lives && !(in_match() && him.last >= me.last)) vs.his_lives--; // unless his own count already has it
    phase = PH_WON; timer = 130; note_t = 0; plat_sfx(res == VR_DUEL_LOST ? SFX_DICE : SFX_COINS, res == VR_DUEL_LOST ? 60 : 100); if (res == VR_DUEL_LOST) game_shake = 8; vs.dirty = 1;
}
static void vs_ready(void) { me.ready = me.ready == VS.lap ? 0 : VS.lap; vs.dirty = 1; plat_sfx(SFX_PLACE, me.ready ? 120 : 90); }
static void vs_round(void) // a round begins
{
    VS.result = VR_WON; vs.out = -1; if (!duel()) { me.fight = 0; return; }
    me.fight = VS.lap; me.score = 0; me.hands = G.hands; G.goal = 1; vs.dirty = 1;
}
static int away_hash(void) { return is_away() ? 1 + (away_ms() > CLAIM_MS) : 0; }
static void vs_text(char *o) // what he is up to
{
    static const char *const OP[] = {"", "Collecting gold", "Shopping", "Opening a pack"};
    double s; int h; his_duel(&s, &h);
    if (is_away()) { strcpy(o, "Not answering..."); return; }
    if (!in_match() || him.stage != VG_PLAY) { strcpy(o, him.stage == VG_OVER ? "Done" : "In the lobby"); return; }
    if (him.lap > me.lap || (him.lap == me.lap && him.ready == him.lap && him.blind == 2)) strcpy(o, him.fight ? "In the duel" : "Ready to duel!");
    else if (him.scr == SC_CASH || him.scr == SC_SHOP || him.scr == SC_PACK) strcpy(o, OP[him.scr - SC_CASH + 1]);
    else sprintf(o, him.scr == SC_PLAY ? "Playing blind %d" : "Before blind %d", him.blind + 1);
}
// once a frame, whatever is on the screen
static void vs_tick(void)
{
    if (screen == SC_NET || room_state()) net_poll();
    if (screen == SC_NET) { int k = wifi_state() * 64 + room_state() * 8 + wifi_count() * 1024; if (k != net_shown) { net_shown = k; touched = 2; } if (room_state() == RM_IN) { vs.host = room_slot() == 0; memset(&him, 0, sizeof him); me.stage = VG_LOBBY; me.match = 0; vs.heard = net_ms(); go(SC_LOBBY); plat_sfx(SFX_FAN, 100); } }
    if (room_state() != RM_IN) { if (me.stage != VG_LOBBY || screen == SC_LOBBY) { if (screen == SC_LOBBY) { go(SC_NET); touched = 2; } } if (!VS.on) return; }
    Peer p; int from, n;
    while ((n = room_recv(&p, sizeof p, &from))) {
        if (n != sizeof p || p.ver != VERSION || from == room_slot()) { if (n > 0 && p.ver != VERSION && screen == SC_LOBBY) err("The other game is another version"); continue; }
        if (him.ver && him.match == p.match && (int16_t)(p.seq - him.seq) <= 0 && away_ms() < 3000) continue; // late or double
        int t = him.taunt_n, had = him.ver; p.name[sizeof p.name - 1] = 0; if (p.tr_n > MAXTR) p.tr_n = MAXTR; if (p.best_type >= NHANDS) p.best_type = 0; if (p.face >= NFACES) p.face = 0;
        for (int i = 0; i < p.tr_n; i++) { if (p.tr[i] >= SPR_T_COUNT) p.tr[i] = 0; if (p.ed[i] > ED_HOLLOW) p.ed[i] = 0; }
        him = p; vs.heard = net_ms();
        if (!had && screen == SC_LOBBY) plat_sfx(SFX_CHIP2, 130);
        if (had && p.taunt_n != t && p.taunt < 4) { char b[64]; snprintf(b, sizeof b, "%s: %s", his_name(), TAUNT[p.taunt]); say(b); note_t = 180; touched = 2; plat_sfx(SFX_CHIP, 60); }
        if (in_match() && him.last >= me.last) vs.his_lives = him.lives;
    }
    if (me.stage == VG_OVER && vs.won != 1 && !me.lives && in_match() && !him.lives && him.stage == VG_OVER) { // both ran out alone at the same time: whoever got further wins
        int a = me.lap * 3 + me.blind, h = him.lap * 3 + him.blind, w = a > h ? 1 : a < h ? 0 : 2; if (w != vs.won) { if (!vs.won) vs_losses--; if (w == 1) vs_wins++; vs.won = w; vs_store(); touched = 2; }
    }
    // my own state
    me.ver = VERSION; me.face = face_choice; me.scr = screen; if (!me.name[0]) plat_name(me.name, sizeof me.name);
    if (VS.on) {
        if (me.lap != VS.lap || me.blind != G.blind) vs.dirty = 1;
        if (me.stage == VG_PLAY) { me.lap = VS.lap; me.blind = G.blind; }
        me.ante = G.ante > 99 ? 99 : G.ante; me.money = G.money; me.best = G.best; me.best_type = G.best_type; me.tr_n = G.tr_n; for (int i = 0; i < G.tr_n; i++) { me.tr[i] = G.tr[i].id; me.ed[i] = G.tr[i].ed; }
        // the score goes out when the animation is over, not before
        if (me.fight && screen == SC_PLAY && (phase <= PH_IDLE || phase == PH_AFTER || phase == PH_WAIT)) { int h = G.hands < 0 ? 0 : G.hands; if (me.score != G.score || me.hands != h) { me.score = G.score; me.hands = h; vs.dirty = 1; } }
        double s; int h; his_duel(&s, &h); if (me.fight) G.goal = s + 1;
        if (me.fight && (phase == PH_IDLE || phase == PH_WAIT)) { int r = duel_result(); if (r >= 0) vs_duel_over(r); }
        if (screen == SC_BLIND && duel() && me.ready == VS.lap && in_match() && him.stage == VG_PLAY && (him.ready == VS.lap || him.last >= VS.lap)) { overlay = OV_NONE; begin_round(); vs.dirty = 1; }
        if (me.stage == VG_PLAY && vs.out < 0) { // he is out, or has walked away
            if (in_match() && him.stage != VG_PLAY && (him.lives == 0 || him.stage == VG_LOBBY)) vs_finish(1);
            else if (in_match() && !him.lives && phase != PH_WON) vs_finish(1);
            else if (him.ver && him.match != me.match && him.stage == VG_LOBBY && !is_away() && away_ms() < 500 && screen != SC_VSOVER && vs.host && me.seq > 300) vs_finish(1);
        }
    } else if (screen == SC_LOBBY && me.stage == VG_LOBBY && !vs.host && him.ver && him.stage == VG_PLAY && him.match != me.match && him.opt[O_DECK] < DECK_COUNT && him.opt[O_STAKE] < STAKES && him.opt[O_LIVES] && him.opt[O_FROM]) vs_begin(him.opt, him.seed, him.match);
    uint32_t now = net_ms(); if (room_state() == RM_IN && (now - vs.sent > (vs.dirty ? 40u : 160u))) vs_send();
    // redraw when something of his that can be seen has changed
    uint32_t k = him.stage * 3 + him.lives * 7 + vs.his_lives * 13 + him.scr * 31 + him.ready * 101 + him.fight * 211 + him.hands * 1009 + him.blind * 4001 + him.lap * 9001 + away_hash() * 20011 + (room_silence() > 4000) * 77 + (uint32_t)him.score * 65537 + him.last * 777767 + him.tr_n * 3331 + him.face * 5557 + him.match * 7001 + (screen == SC_LOBBY ? room_ping() / 8 * 99 + him.name[0] * 11 + (him.opt[0] + him.opt[1] * 8 + him.opt[2] * 64 + him.opt[3] * 512 + him.opt[4] * 8192) * 3u : 0);
    if (k != vs.shown) { vs.shown = k; touched = 2; }
}

// ---- buttons
static const char *const KROW[4] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM.:_"};
static char klab[40][2], vlab[O_COUNT][28];
static void vs_build(void)
{
    static const char *const NF[2] = {"Nothing lost", "Costs a life"};
    if (screen == SC_NET) {
        int w = wifi_state(), up = w == WF_UP, busy = room_state() == RM_HELLO;
        if (w == WF_CHOOSE) {
            for (int i = 0; i < wifi_count() && i < 5; i++) box(ID_AP + i, 6, 24 + i * 25, 244, 23);
            btn(ID_WIFI, 20, 162, 100, 26, "Search again", BLUE, 1); btn(ID_BACK, 136, 162, 100, 26, "Back", GREY, 1); return;
        }
        if (up) {
            int ok = net_host[0] && !busy;
            btn(ID_HOST, 28, 34, 200, 28, "Open a room", RED, ok); btn(ID_JOIN, 28, 66, 200, 28, "Join with a code", GREEN, ok); btn(ID_QUICK, 28, 98, 200, 28, "Anyone who is waiting", VIOLET, ok);
            btn(ID_ADDR, 28, 130, 200, 24, net_host[0] ? "Change server" : "Set the server address", AMBER, !busy);
        } else if (w == WF_FAILED) btn(ID_WIFI, 48, 110, 160, 28, "Search for networks", BLUE, 1);
        btn(ID_BACK, 78, 162, 100, 26, "Back", GREY, 1);
    } else if (screen == SC_KEYS) {
        for (int r = 0; r < 4; r++) for (int c = 0; c < 10; c++) { int k = r * 10 + c, ch = KROW[r][c]; if (kb_low && ch >= 'A' && ch <= 'Z') ch += 32; klab[k][0] = ch; btn(ID_KEY + k, 4 + c * 25, 44 + r * 27, 23, 24, klab[k], r ? PANEL2 : BLUE, kb_mode != KB_CODE || (r && ch >= 'A')); }
        btn(ID_KDEL, 4, 160, 56, 28, "Delete", AMBER, kb[0]); btn(ID_KLOW, 64, 160, 40, 28, kb_low ? "ABC" : "abc", GREY, kb_mode != KB_CODE); btn(ID_BACK, 108, 160, 66, 28, "Cancel", GREY, 1); btn(ID_KOK, 178, 160, 74, 28, "OK", GREEN, kb_mode == KB_CODE ? strlen(kb) == 4 : 1);
    } else if (screen == SC_LOBBY) {
        static const uint8_t lo[O_COUNT] = {1, 1, 0, 0, 0}, hi[O_COUNT] = {9, 4, 1, DECK_COUNT - 1, STAKES - 1}; const uint8_t *o = vs.host ? me.opt : him.ver ? him.opt : me.opt;
        sprintf(vlab[O_LIVES], "%d", o[O_LIVES]); sprintf(vlab[O_FROM], "Ante %d", o[O_FROM]); strcpy(vlab[O_FAIL], NF[o[O_FAIL] & 1]); snprintf(vlab[O_DECK], 28, "%s", DECKS[o[O_DECK] % DECK_COUNT][0]); snprintf(vlab[O_STAKE], 28, "%s", STAKE[o[O_STAKE] % STAKES][0]);
        for (int i = 0; i < O_COUNT && vs.host; i++) { btn(ID_OPT + i * 2, 96, 6 + i * 24, 24, 20, "<", BLUE, me.opt[i] > lo[i]); btn(ID_OPT + i * 2 + 1, 226, 6 + i * 24, 24, 20, ">", BLUE, me.opt[i] < hi[i]); }
        btn(ID_OPT + 10, 6, 130, 24, 24, "<", VIOLET, 1); btn(ID_OPT + 11, 70, 130, 24, 24, ">", VIOLET, 1);
        btn(ID_START, 104, 130, 146, 28, vs.host ? "Start the match" : "The host starts", RED, vs.host && him.ver && !is_away() && him.stage == VG_LOBBY); btn(ID_BACK, 104, 163, 146, 24, "Leave", GREY, 1);
    } else if (screen == SC_VSOVER) { btn(ID_AGAIN, 58, 118, 140, 30, "Back to the lobby", GREEN, timer <= 0); btn(ID_QUIT, 58, 154, 140, 28, "Leave", GREY, timer <= 0); }
}
static void open_keys(int mode, const char *was) { go(SC_KEYS); kb_mode = mode; kb_low = mode == KB_HOST; snprintf(kb, sizeof kb, "%s", was); }
static void open_room(int mode, const char *code) { want_mode = mode; me.stage = VG_LOBBY; me.match = 0; room_open(net_host, GAME_ID, mode, code, 2); touched = 2; }
static void vs_input(int id, const Input *in)
{
    if (screen == SC_NET) {
        if (id == ID_BACK) { room_close(); if (wifi_state() != WF_UP) wifi_end(); go(SC_TITLE); }
        if (id == ID_WIFI) wifi_scan();
        if (id == ID_HOST || id == ID_QUICK) open_room(id == ID_HOST ? ROOM_CREATE : ROOM_QUICK, "");
        if (id == ID_JOIN) open_keys(KB_CODE, "");
        if (id == ID_ADDR) open_keys(KB_HOST, net_host);
        if (id >= ID_AP && id < ID_AP + 5) { int i = id - ID_AP; if (!wifi_usable(i)) err("A DS can't join WPA networks"); else if (wifi_security(i) == SEC_WEP) { kb_ap = i; open_keys(KB_WEP, ""); } else { wifi_pick(i, 0); cfg_store(); } touched = 2; }
    } else if (screen == SC_KEYS) {
        int n = strlen(kb), max = kb_mode == KB_CODE ? 4 : kb_mode == KB_WEP ? 32 : sizeof net_host - 1;
        if (id >= ID_KEY && id < ID_KEY + 40) { if (n < max) { kb[n] = klab[id - ID_KEY][0]; kb[n + 1] = 0; plat_sfx(SFX_CHIP, 130); } else err("That's long enough"); }
        if ((id == ID_KDEL || (in->pressed & BTN_Y)) && n) { kb[n - 1] = 0; plat_sfx(SFX_CHIP, 90); }
        if (id == ID_KLOW) { kb_low ^= 1; plat_sfx(SFX_CHIP, 110); }
        if (id == ID_BACK) go(SC_NET);
        if (id == ID_KOK) {
            int m = kb_mode; plat_sfx(SFX_CHIP2, 110); go(SC_NET);
            if (m == KB_HOST) { strcpy(net_host, kb); cfg_store(); }
            if (m == KB_CODE) open_room(ROOM_JOIN, kb);
            if (m == KB_WEP) { wifi_pick(kb_ap, kb); cfg_store(); }
        }
    } else if (screen == SC_LOBBY) {
        if (id >= ID_OPT && id < ID_OPT + 10) { me.opt[(id - ID_OPT) / 2] += (id - ID_OPT) & 1 ? 1 : -1; vs.dirty = 1; plat_sfx(SFX_CHIP, 110); }
        if (id == ID_OPT + 10 || id == ID_OPT + 11) { face_choice = (face_choice + (id == ID_OPT + 11 ? 1 : NFACES - 1)) % NFACES; vs.dirty = 1; plat_sfx(SFX_PLACE, 110); }
        if (id == ID_BACK) { vs_leave(); vs_store(); go(SC_NET); }
        if (id == ID_START) { vs_store(); int m = (me.match > him.match ? me.match : him.match) + 1; m = m > 250 ? 1 : m; vs_begin(me.opt, (net_ms() * 2654435761u) ^ (uint32_t)frame * 40503u, m); }
    } else if (screen == SC_VSOVER) {
        if (timer > 0) timer--;
        if (id == ID_QUIT) { vs_leave(); go(SC_TITLE); }
        if (id == ID_AGAIN) { VS.on = 0; me.stage = VG_LOBBY; vs.dirty = 1; go(room_state() == RM_IN ? SC_LOBBY : SC_NET); }
    }
}

// ---- pictures
static void heart(FB f, int x, int y, int full)
{
    static const uint8_t row[6] = {0x36, 0x7F, 0x7F, 0x3E, 0x1C, 0x08}, in[6] = {0, 0x36, 0x3E, 0x1C, 0x08, 0};
    for (int j = 0; j < 6; j++) for (int i = 0; i < 7; i++) if (row[j] >> i & 1) g_pixel(f, x + i, y + j, full ? (j == 1 && i == 1 ? WHITE : RGB(31, 7, 9)) : in[j] >> i & 1 ? RGB(6, 4, 8) : RGB(13, 10, 14));
}
static void hearts(FB f, int x, int y, int n, int max) { for (int i = 0; i < max; i++) heart(f, x + i * 8, y, i < n); }
static void face(FB f, int k, int x, int y) { g_img(f, icon(IC_BOSS, FACES[k % NFACES]), 32, 32, x, y); }
static void rival_strip(FB f, int y) // one line about him
{
    char b[40]; panel(f, 82, y, 168, 15, PANEL); g_text_shadow(f, 87, y + 4, his_name(), RGB(31, 20, 12), INK, 1); int w = g_textw(his_name(), 1);
    hearts(f, 92 + w, y + 4, vs.his_lives, me.opt[O_LIVES]); vs_text(b); int x = 97 + w + me.opt[O_LIVES] * 8; if (x + g_textw(b, 1) < 248) g_text(f, x, y + 4, b, DIM, 1);
}
static void rival_box(FB f, int y) // the opponent of a duel
{
    char b[48], n[24]; double s; int h; his_duel(&s, &h);
    panel(f, 82, y, 168, 44, RGB(9, 4, 7)); face(f, him.face, 85, y + 6 + bob(0)); g_text_shadow(f, 121, y + 5, his_name(), RGB(31, 20, 12), INK, 1); hearts(f, 246 - me.opt[O_LIVES] * 8, y + 6, vs.his_lives, me.opt[O_LIVES]);
    if (h == 99) { vs_text(b); g_text(f, 121, y + 20, b, DIM, 1); return; }
    fmt_num(s, n); snprintf(b, sizeof b, "Score %s", n); g_text_shadow(f, 121, y + 18, b, WHITE, INK, 1); if (is_away()) strcpy(b, "Not answering..."); else sprintf(b, h == 1 ? "1 hand left" : h ? "%d hands left" : "No hands left", h); g_text(f, 121, y + 30, b, h ? GOLD : DIM, 1);
}
static void trinket_line(FB f, const Peer *p, int x, int y, int w)
{
    int n = p->tr_n, st = n > 1 ? (w - 34) / (n - 1) : 0; if (st > 36) st = 36;
    for (int i = 0; i < n; i++) { Trinket t = {p->tr[i], p->ed[i], 0, 0, 0}; draw_trinket(f, x + i * st, y, &t, 0); }
}
static void vs_top(FB f)
{
    char b[64], n[24];
    if (screen == SC_NET || screen == SC_KEYS) {
        logo(f, 16); static const char *const T[] = {"Two players, one seed.", "Play two blinds of every ante alone,", "then your rival is the boss.", "The lower score loses a life."}; panel(f, 24, 104, 208, 60, PANEL);
        for (int i = 0; i < 4; i++) ctext(f, 128, 110 + i * 13, T[i], i ? WHITE : GOLD);
        sprintf(b, "Matches won %d    lost %d", vs_wins, vs_losses); ctext(f, 128, 174, b, DIM); return;
    }
    if (screen == SC_LOBBY) {
        ctext(f, 128, 10, "Room", DIM); int w = g_textw(room_code(), 5); g_text_outline(f, 128 - w / 2, 22, room_code(), GOLD, INK, 5); ctext(f, 128, 64, "Tell this code to your rival", WHITE);
        for (int i = 0; i < 2; i++) { int x = 14 + i * 122, on = !i || (him.ver && !is_away()); panel(f, x, 80, 106, 86, PANEL); if (!i || him.ver) { int q = FACES[(i ? him.face : face_choice) % NFACES]; p_window(f, x + 8, 86, 90, 64, i ? RGB(20, 5, 7) : RGB(6, 11, 20), RGB(3, 2, 5)); if (!i || on) g_img(f, big_face(q), 64, 64, x + 21, 85 + bob(i)); else g_img(f, icon(IC_BOSS, q), 32, 32, x + 37, 102); } ctext(f, x + 53, 154, i ? him.ver ? his_name() : "Nobody yet" : me.name, on ? WHITE : DIM); }
        g_text_outline(f, 128 - g_textw("VS", 2) / 2, 114, "VS", RGB(31, 8, 9), INK, 2);
        if (him.ver && is_away()) strcpy(b, "Your rival is not answering"); else if (him.ver && him.stage != VG_LOBBY) strcpy(b, "Your rival is still in the last match"); else if (him.ver) sprintf(b, "Connected, %d ms to the server", room_ping() < 0 ? 0 : room_ping() / 8 * 8); else strcpy(b, "Waiting for somebody to join...");
        ctext(f, 128, 176, b, DIM); return;
    }
    const char *s = vs.won == 2 ? "A Draw" : vs.won ? "You Win" : "You Lose"; g_text_outline(f, 128 - g_textw(s, 3) / 2, 8, s, vs.won ? GOLD : RGB(31, 8, 9), INK, 3);
    for (int i = 0; i < 2; i++) { const Peer *p = i ? &him : &me; int y = 38 + i * 77; panel(f, 4, y, 248, 74, PANEL); face(f, p->face, 8, y + 4); g_text_shadow(f, 44, y + 6, i ? his_name() : p->name, i ? RGB(31, 20, 12) : GOLD, INK, 1);
        hearts(f, 246 - me.opt[O_LIVES] * 8, y + 7, i ? vs.his_lives : me.lives, me.opt[O_LIVES]); fmt_num(p->best, n); snprintf(b, sizeof b, "Ante %d   best %s, %s", p->ante, n, HAND[p->best_type].name); g_text(f, 44, y + 19, b, WHITE, 1); trinket_line(f, p, 42, y + 29, 206); }
}
static void vs_bottom(FB f)
{
    char b[96];
    if (screen == SC_NET) {
        int w = wifi_state(), r = room_state();
        if (w == WF_CHOOSE) {
            ctext(f, 128, 8, wifi_count() ? "Choose a wifi network" : "No networks found", WHITE);
            for (int i = 0; i < wifi_count() && i < 5; i++) { int y = 24 + i * 25, ok = wifi_usable(i); static const char *const S[] = {"Open", "WEP", "WPA"}; panel(f, 6, y, 244, 22, ok ? PANEL2 : PANEL); snprintf(b, 28, "%s", wifi_name(i)); g_text(f, 34, y + 7, b, ok ? WHITE : DIM, 1); for (int k = 0; k < 3; k++) g_fill(f, 14 + k * 5, y + 15 - k * 4, 3, 3 + k * 4, k < wifi_bars(i) ? GREEN : LINE); const char *q = S[wifi_security(i)]; g_text(f, 242 - g_textw(q, 1), y + 7, q, ok ? GOLD : RGB(24, 9, 9), 1); }
            return;
        }
        if (w != WF_UP) {
            const char *t = w == WF_NONE ? "The wifi of this console did not start." : w == WF_FAILED ? "No connection. The DS and DS Lite can only join open or WEP networks on 2.4 GHz: a phone hotspot without a password works." : w == WF_SCANNING ? "Looking for networks..." : "Connecting to the wifi...";
            panel(f, 28, 40, 200, 60, PANEL); g_text_wrap(f, 36, 48, 186, t, WHITE, 0, 11); return;
        }
        const char *t = r == RM_HELLO ? "Calling the server..." : r == RM_BADHOST ? "That server name does not exist" : r == RM_NOREPLY ? "The server does not answer" : r == RM_NOROOM ? "There is no room with that code" : r == RM_FULL ? "That room is full" : r == RM_BUSY ? "The server is full" : net_host[0] ? net_host : "First tell the game where the server is";
        ctext(f, 128, 14, t, r > RM_IN ? RGB(31, 14, 12) : r == RM_HELLO ? GOLD : WHITE);
    } else if (screen == SC_KEYS) {
        ctext(f, 128, 5, kb_mode == KB_HOST ? "Server address, like 192.168.1.20" : kb_mode == KB_CODE ? "The 4 letters of the room" : "The WEP key of the network", DIM); panel(f, 28, 17, 200, 21, PANEL);
        snprintf(b, sizeof b, "%s_", kb); int k = kb_mode == KB_CODE ? 2 : 1; g_text(f, 128 - g_textw(b, k) / 2, k == 2 ? 20 : 24, b, GOLD, k);
    } else if (screen == SC_LOBBY) {
        static const char *const L[O_COUNT] = {"Lives", "First duel", "Failed blind", "Deck", "Difficulty"};
        for (int i = 0; i < O_COUNT; i++) { int y = 6 + i * 24; g_text_shadow(f, 8, y + 6, L[i], WHITE, INK, 1); panel(f, 122, y, 102, 19, PANEL); ctext(f, 173, y + 6, vlab[i], GOLD); }
        face(f, face_choice, 34, 124 + bob(1)); ctext(f, 50, 160, "Your face", DIM);
    } else if (screen == SC_VSOVER) {
        g_text_wrap(f, 40, 30, 180, vs.won == 2 ? "Both of you ran out of lives." : vs.won ? "The table is yours. Your rival's trinkets are up there, in case you want to gloat." : "Out of lives. Have a look at what beat you.", WHITE, INK, 11);
        if (is_away() || !him.ver) ctext(f, 128, 86, "Your rival has left", DIM); else if (him.stage == VG_LOBBY) { sprintf(b, "%s wants another round", his_name()); ctext(f, 128, 86, b, GOLD); }
    }
}
