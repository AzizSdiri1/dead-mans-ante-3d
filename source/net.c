#include "net.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#ifdef ARM9
#include <nds.h>
#include <wfc.h>
#include <dswifi9.h>
#include <time.h>
#define SOCK_CLOSE closesocket
#else
#include <time.h>
#include <unistd.h>
#define SOCK_CLOSE close
#endif

char net_host[48]; static char my_ssid[33], my_key[33]; 
#ifdef ARM9
static int auto_done;
#endif
static void take_line(char **t, char *o, int n) { int k = strcspn(*t, "\r\n"); snprintf(o, n, "%.*s", k < n ? k : n - 1, *t); *t += k; if (**t == '\r') ++*t; if (**t == '\n') ++*t; }
void net_cfg_read(char *t) { take_line(&t, net_host, sizeof net_host); take_line(&t, my_ssid, sizeof my_ssid); take_line(&t, my_key, sizeof my_key); }
int net_cfg_write(char *o) { return sprintf(o, "%s\n%s\n%s\n", net_host, my_ssid, my_key); }

// ------------------------------------------------------------------ clock and wifi
#ifdef ARM9
uint32_t net_ms(void) { static int on; if (!on) { on = 1; tickInit(); } return tickGetCount() * 64000 / SYSTEM_CLOCK; }
static int wf = WF_OFF, inited; static uint32_t wf_t; static WlanBssDesc *aps; static unsigned ap_n; static WlanAuthData auth; // auth must be in main RAM
static WlanBssDesc list[WLAN_MAX_BSS_ENTRIES], chosen;
static int prepare(void)
{
    if (inited) return 1;
    if (!Wifi_InitDefault(INIT_ONLY)) { wf = WF_NONE; return 0; }
    return inited = 1;
}
void wifi_begin(void)
{
    if (!prepare()) return;
    if (Wifi_AssocStatus() == ASSOCSTATUS_ASSOCIATED) { wf = WF_UP; return; }
    if (wfcGetNumSlots() && wfcBeginAutoConnect()) { wf = WF_CONNECTING; wf_t = net_ms(); } else wifi_scan();
}
void wifi_scan(void)
{
    static const WlanBssScanFilter all = {.channel_mask = UINT32_MAX, .target_bssid = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff}};
    if (!prepare()) return;
    wf = wfcBeginScan(&all) ? WF_SCANNING : WF_FAILED; wf_t = net_ms();
}
const char *wifi_name(int i); void wifi_pick(int i, const char *key);
static void wifi_poll(void)
{
    static int empty; if (wf == WF_SCANNING) {
        aps = wfcGetScanBssList(&ap_n);
        if (aps) { // strongest first, nameless ones left out
            unsigned n = 0; for (unsigned i = 0; i < ap_n; i++) if (aps[i].ssid_len) { unsigned j = n++; while (j && list[j - 1].rssi < aps[i].rssi) { list[j] = list[j - 1]; j--; } list[j] = aps[i]; }
            ap_n = n; wf = WF_CHOOSE; if (!n && ++empty < 4) { wifi_scan(); return; } empty = 0; // a scan now and then hears nothing
            for (int i = 0; i < (int)n && !auto_done; i++) if (my_ssid[0] && !strcmp(wifi_name(i), my_ssid)) { auto_done = 1; wifi_pick(i, my_key); return; } // the one from last time
        } else if (net_ms() - wf_t > 15000) wf = WF_FAILED;
    } else if (wf == WF_CONNECTING || wf == WF_UP) {
        int s = Wifi_AssocStatus();
        if (s == ASSOCSTATUS_ASSOCIATED) wf = WF_UP;
        else if (wf == WF_UP) { wf = WF_CONNECTING; wf_t = net_ms(); if (chosen.ssid_len) wfcBeginConnect(&chosen, &auth); else wfcBeginAutoConnect(); } // dropped: go back
        else if ((s == ASSOCSTATUS_DISCONNECTED && net_ms() - wf_t > 1000) || net_ms() - wf_t > 30000) wf = WF_FAILED;
    }
}
int wifi_state(void) { return wf; }
int wifi_count(void) { return wf == WF_CHOOSE ? (int)ap_n : 0; }
const char *wifi_name(int i) { static char s[WLAN_MAX_SSID_LEN + 1]; memcpy(s, list[i].ssid, list[i].ssid_len); s[list[i].ssid_len] = 0; return s; }
int wifi_bars(int i) { return wlanCalcSignalStrength(list[i].rssi); }
int wifi_security(int i) { return list[i].auth_mask >> WlanBssAuthType_WPA_PSK_TKIP ? SEC_WPA : list[i].auth_mask & 0xE ? SEC_WEP : SEC_OPEN; }
int wifi_usable(int i) { return wifi_security(i) != SEC_WPA || isDSiMode(); }
void wifi_pick(int i, const char *key)
{
    chosen = list[i]; if (key != my_key) snprintf(my_key, sizeof my_key, "%s", key ? key : ""); snprintf(my_ssid, sizeof my_ssid, "%s", wifi_name(i)); auto_done = 1; memset(&auth, 0, sizeof auth); int n = key ? strlen(key) : 0, s = wifi_security(i);
    if (s == SEC_OPEN) chosen.auth_type = WlanBssAuthType_Open;
    else if (s == SEC_WEP) {
        uint8_t k[32] = {0}; int m = n; // typed as text (5, 13 or 16 letters) or as hex digits (10, 26 or 32)
        if (n == 10 || n == 26 || n == 32) { m = n / 2; for (int j = 0; j < m; j++) { char h[3] = {key[j * 2], key[j * 2 + 1], 0}; k[j] = strtol(h, 0, 16); } } else memcpy(k, key ? key : "", n > 16 ? 16 : n);
        chosen.auth_type = m == 5 ? WlanBssAuthType_WEP_40 : m == 13 ? WlanBssAuthType_WEP_104 : WlanBssAuthType_WEP_128; memcpy(auth.wep_key, k, 16);
    } else { chosen.auth_type = 31 - __builtin_clz(list[i].auth_mask); wfcDeriveWpaKey(&auth, chosen.ssid, chosen.ssid_len, key ? key : "", n); }
    wf = wfcBeginConnect(&chosen, &auth) ? WF_CONNECTING : WF_FAILED; wf_t = net_ms();
}
void wifi_end(void) { if (inited) Wifi_DisconnectAP(); chosen.ssid_len = 0; wf = WF_OFF; }
#else
uint32_t net_ms(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }
static int wf = WF_OFF;
void wifi_begin(void) { wf = WF_UP; }
void wifi_scan(void) { wf = WF_CHOOSE; }
static void wifi_poll(void) { }
int wifi_state(void) { return wf; }
int wifi_count(void) { return wf == WF_CHOOSE ? 4 : 0; }
const char *wifi_name(int i) { static const char *const N[] = {"Phone hotspot", "Neighbours", "Old router", "Home"}; return N[i]; }
int wifi_bars(int i) { return 3 - i / 2; }
int wifi_security(int i) { return i == 0 ? SEC_OPEN : i == 2 ? SEC_WEP : SEC_WPA; }
int wifi_usable(int i) { return wifi_security(i) != SEC_WPA; }
void wifi_pick(int i, const char *key) { (void)i; (void)key; wf = WF_UP; }
void wifi_end(void) { wf = WF_OFF; }
#endif

// ------------------------------------------------------------------ room
enum { T_HELLO = 1, T_WELCOME, T_ERROR, T_DATA, T_PING, T_BYE };
typedef struct __attribute__((packed)) { char magic[4]; uint8_t type, game, arg, count; uint32_t token; char code[4]; } Hdr;
static int sock = -1, rm, mode, game_id, seats, slot, mask, ping = -1; static uint32_t token, t_hello, t_heard, t_open; static struct sockaddr_in to; static char code[5];
enum { QN = 24 }; static struct { uint16_t n; uint8_t slot; uint8_t d[NET_MAX]; } q[QN]; static int qh, qt; // packets waiting for the game

static void send_pkt(int type, const void *data, int n)
{
    static uint8_t b[sizeof(Hdr) + NET_MAX]; Hdr h = {{'D', 'S', 'R', '1'}, type, game_id, mode, seats, token, {0}};
    if (sock < 0 || n > NET_MAX) return;
    memcpy(h.code, code, 4); memcpy(b, &h, sizeof h); if (n) memcpy(b + sizeof h, data, n);
    sendto(sock, b, sizeof h + n, 0, (struct sockaddr *)&to, sizeof to);
}
void room_open(const char *host, int game, int m, const char *c, int players)
{
    char name[64]; int port = 7777; room_close();
    snprintf(name, sizeof name, "%s", host); char *colon = strchr(name, ':'); if (colon) { *colon = 0; port = atoi(colon + 1); }
    game_id = game; mode = m; seats = players; memset(code, 0, sizeof code); if (c) snprintf(code, sizeof code, "%s", c);
    memset(&to, 0, sizeof to); to.sin_family = AF_INET; to.sin_port = htons(port); mask = 0; ping = -1; qh = qt = 0;
    unsigned a, b, d, e; char x; // plain addresses need no lookup
    if (sscanf(name, "%u.%u.%u.%u%c", &a, &b, &d, &e, &x) == 4) to.sin_addr.s_addr = htonl(a << 24 | b << 16 | d << 8 | e);
    else { struct hostent *h = name[0] ? gethostbyname(name) : 0; if (!h || !h->h_addr_list[0]) { rm = RM_BADHOST; return; } memcpy(&to.sin_addr, h->h_addr_list[0], 4); }
    sock = socket(AF_INET, SOCK_DGRAM, 0); if (sock < 0) { rm = RM_BADHOST; return; }
    int on = 1; ioctl(sock, FIONBIO, &on);
    if (!token) { token = net_ms() * 2654435761u; token ^= token >> 13; for (const char *s = name; *s; s++) token = token * 31 + *s;
#ifdef ARM9
        { const uint8_t *id = (const uint8_t *)g_envUserSettings; for (int i = 0; i < 32; i++) token = token * 31 + id[i]; for (int i = 0; i < 6; i++) token = token * 31 + g_envExtraInfo->wlmgr_macaddr[i]; token = token * 31 + (uint32_t)REG_VCOUNT + (uint32_t)time(0); }
#else
        token = token * 31 + getpid();
#endif
        if (!token) token = 1; }
    rm = RM_HELLO; t_open = t_heard = net_ms(); t_hello = t_open - 10000;
}
void room_close(void) { if (sock >= 0) { if (rm == RM_IN) send_pkt(T_BYE, 0, 0); SOCK_CLOSE(sock); sock = -1; } rm = RM_OFF; mask = 0; if (token) token = token * 1664525 + 1013904223; }
void net_poll(void)
{
    wifi_poll(); if (sock < 0) return;
    static uint8_t b[sizeof(Hdr) + NET_MAX + 8]; uint32_t now = net_ms(); int n; struct sockaddr_in from; socklen_t fl = sizeof from; // the DS library insists on being given an address
    for (int k = 0; k < 32 && (n = recvfrom(sock, b, sizeof b, 0, (struct sockaddr *)&from, &fl)) > 0; k++) {
        Hdr h; if (n < (int)sizeof h) continue;
        memcpy(&h, b, sizeof h); if (memcmp(h.magic, "DSR1", 4) || h.game != game_id) continue;
        n -= sizeof h;
        if (h.type == T_DATA) { t_heard = now; if (rm != RM_IN || n > NET_MAX || !n) continue; int nx = (qh + 1) % QN; if (nx == qt) qt = (qt + 1) % QN; q[qh].n = n; q[qh].slot = h.arg; memcpy(q[qh].d, b + sizeof h, n); qh = nx; continue; }
        if (h.token != token) continue;
        t_heard = now;
        if (h.type == T_WELCOME) { rm = RM_IN; slot = h.arg; mask = h.count; memcpy(code, h.code, 4); mode = 4 + slot; } // from now on: "I was here", so the room survives a restart of the server
        if (h.type == T_ERROR && h.arg == 4) { token = token * 1664525 + 1013904223 + (now & 0xFF); if (rm != RM_IN) t_hello = now - 10000; continue; } // another console has the same token
        if (h.type == T_ERROR) { rm = h.arg == 1 ? RM_NOROOM : h.arg == 2 ? RM_FULL : RM_BUSY; SOCK_CLOSE(sock); sock = -1; return; }
        if (h.type == T_PING && n == 4) { uint32_t t; memcpy(&t, b + sizeof h, 4); int d = now - t; ping = ping < 0 ? d : (ping * 3 + d) / 4; }
    }
    if (now - t_hello >= (rm == RM_IN ? 1000u : 400u)) { t_hello = now; send_pkt(T_HELLO, 0, 0); if (rm == RM_IN) send_pkt(T_PING, &now, 4); }
    if (rm == RM_HELLO && now - t_open > 8000) { rm = RM_NOREPLY; SOCK_CLOSE(sock); sock = -1; }
}
int room_state(void) { return rm; }
int room_slot(void) { return slot; }
int room_mask(void) { return mask; }
const char *room_code(void) { return code; }
int room_silence(void) { return net_ms() - t_heard; }
int room_ping(void) { return ping; }
void room_send(const void *d, int n) { if (rm == RM_IN) send_pkt(T_DATA, d, n); }
int room_recv(void *d, int max, int *s)
{
    if (qt == qh) return 0;
    int n = q[qt].n; if (n > max) n = max;
    memcpy(d, q[qt].d, n); if (s) *s = q[qt].slot;
    qt = (qt + 1) % QN; return n;
}
