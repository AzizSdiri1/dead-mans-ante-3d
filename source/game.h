// Platform-independent game core, driven by main.c (DS) and host.c (PC tests).
#pragma once
#include <stdint.h>
enum { BTN_A = 1, BTN_B = 2, BTN_X = 4, BTN_Y = 8, BTN_L = 16, BTN_R = 32, BTN_START = 64, BTN_SELECT = 128,
       BTN_UP = 256, BTN_DOWN = 512, BTN_LEFT = 1024, BTN_RIGHT = 2048 };
typedef struct { uint32_t pressed, held; int touching, tx, ty; } Input;
void game_init(uint32_t seed);
void game_update(const Input *in);
// 256x192, pixels without bit 15 show the background. Keep both buffers between calls: screens that
// did not change are left alone. Returns which were redrawn (1 top, 2 bottom).
int game_render(uint16_t *top, uint16_t *bottom);
// what is behind the drawing (scene, fog, sprites): see game_layers and Layer in looks.h
extern int game_shake;                               // top screen offset in pixels
// provided by the platform
void plat_sfx(int id, int pitch);                    // pitch in percent
void plat_music(int id, int pitch);                  // 0 table, 1 shop
void plat_save(const void *data, int size);
int plat_load(void *data, int size);                 // returns bytes read
void plat_file_save(const char *path, const void *data, int size);  // small extra files, for online play
int plat_file_load(const char *path, void *data, int size);
void plat_name(char *out, int size);                 // what the owner of the console is called
