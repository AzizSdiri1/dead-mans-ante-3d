// Online play for DS homebrew: joining a wifi network, then a room on the relay server (server/relay.py).
// Nothing here blocks for long: call net_poll() once a frame. On the PC the same code runs on normal sockets.
#pragma once
#include <stdint.h>

enum { WF_OFF, WF_CONNECTING, WF_SCANNING, WF_CHOOSE, WF_FAILED, WF_UP, WF_NONE }; // WF_CHOOSE: the list of networks is ready; WF_NONE: no wifi hardware
enum { RM_OFF, RM_RESOLVE, RM_HELLO, RM_IN, RM_BADHOST, RM_NOREPLY, RM_NOROOM, RM_FULL, RM_BUSY };
enum { ROOM_JOIN, ROOM_CREATE, ROOM_QUICK };
enum { NET_MAX = 480 }; // biggest payload

uint32_t net_ms(void);
void net_poll(void);

// ---- wifi
void wifi_begin(void);                // tries the connections saved in the DS (Nintendo WFC settings) first
void wifi_scan(void);
int wifi_state(void), wifi_count(void);
const char *wifi_name(int i); int wifi_bars(int i);
enum { SEC_OPEN, SEC_WEP, SEC_WPA }; int wifi_security(int i);
int wifi_usable(int i);               // a DS or DS Lite can't do WPA, a DSi can
void wifi_pick(int i, const char *key);
void wifi_end(void);

// ---- settings shared by all games: /ds-online.cfg on the card. Line 1 the server, 2 the wifi network to join by itself, 3 its WEP key
extern char net_host[48];
void net_cfg_read(char *text);        // takes the text apart (and changes it)
int net_cfg_write(char *out);         // up to 160 bytes, returns the length

// ---- room
void room_open(const char *host, int game, int mode, const char *code, int players); // host: "name" or "name:port"
void room_close(void);
int room_state(void), room_slot(void), room_mask(void); // mask: which seats have somebody there right now
const char *room_code(void);
int room_silence(void);               // ms since the server was last heard
int room_ping(void);                  // round trip to the server in ms, -1 unknown
void room_send(const void *data, int n);
int room_recv(void *data, int max, int *slot); // bytes, 0 = nothing waiting
