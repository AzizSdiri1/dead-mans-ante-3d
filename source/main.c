// Nintendo DS front end. Each screen shows, from back to front: a painted scene made of tiles whose palette flickers like candle light,
// fog that drifts over it, hardware sprites (flames, shadows, dust), the 16-bit picture the game core draws into, and more sprites (sparks).
// On the top screen the opponent sits between the scene and the sprites: a 16-bit picture in its own 128 KB (bank B) that the hardware scales and turns.
// Video memory of each screen (128 KB): 0-4 empty, 4-24 scene, 24-28 fog or more scene, 28-32 maps, 32-128 the picture. The empty part comes
// up when the picture is moved past its last line.
#include <nds.h>
#include <fat.h>
#include <stdio.h>
#include <time.h>
#include "assets.h"
#include "game.h"
#include "looks.h"

static u16 frame_top[256 * 192] __attribute__((aligned(32))), frame_bot[256 * 192] __attribute__((aligned(32)));
static int have_fat, mus_ch = -1, mus_id = -1, mus_pitch;
#define SAVE "/dead-mans-ante-3d.sav"

void plat_sfx(int id, int pitch)
{
    static const struct { const uint8_t *d; int n; } S[SFX_COUNT] = {
#define X(a, b) [SFX_##a] = {sfx_##b, sfx_##b##_size}
        X(SLIDE, slide), X(SLIDE2, slide2), X(SLIDE3, slide3), X(PLACE, place), X(PLACE2, place2), X(FAN, fan), X(SHUFFLE, shuffle), X(CHIP, chip),
        X(CHIP2, chip2), X(STACK, stack), X(STACK2, stack2), X(COINS, coins), X(PACK, pack), X(DICE, dice), X(SHOVE, shove), X(VOICE, voice), X(SLAM, slam), X(LEAN, lean), X(HURT, hurt), X(BURN, burn), X(SNUFF, snuff)};
    soundPlaySample(S[id].d, SoundFormat_ADPCM, S[id].n & ~3, SFX_RATE * pitch / 100, 127, 64, false, 0);
}

void plat_music(int id, int pitch)
{
    if (id == mus_id) { if (pitch != mus_pitch && mus_ch >= 0) soundSetFreq(mus_ch, MUS_RATE * pitch / 100); mus_pitch = pitch; return; }
    if (mus_ch >= 0) soundKill(mus_ch);
    mus_id = id; mus_pitch = pitch;
    // the loop point is counted in words and must skip the ADPCM header
    static const struct { const uint8_t *d; int n; } M[] = {{mus_table, mus_table_size}, {mus_shop, mus_shop_size}, {mus_boss, mus_boss_size}};
    mus_ch = soundPlaySample(M[id].d, SoundFormat_ADPCM, M[id].n & ~3, MUS_RATE * pitch / 100, 105, 64, true, 1);
}

void plat_save(const void *d, int n)
{
    if (!have_fat) return;
    FILE *f = fopen(SAVE, "wb"); if (f) { fwrite(d, 1, n, f); fclose(f); }
}
int plat_load(void *d, int n)
{
    FILE *f = have_fat ? fopen(SAVE, "rb") : NULL; if (!f) return 0;
    int got = fread(d, 1, n, f); fclose(f); return got;
}

void plat_file_save(const char *path, const void *d, int n) { FILE *f = have_fat ? fopen(path, "wb") : NULL; if (f) { fwrite(d, 1, n, f); fclose(f); } }
int plat_file_load(const char *path, void *d, int n) { FILE *f = have_fat ? fopen(path, "rb") : NULL; if (!f) return 0; int got = fread(d, 1, n, f); fclose(f); return got; }
void plat_name(char *o, int n) // the name from the DS settings, without letters the font does not have
{
    int k = 0; for (int i = 0; i < PersonalData->nameLen && i < 10 && k < n - 1; i++) { int c = PersonalData->name[i]; if (c >= 32 && c < 127) o[k++] = c; }
    o[k] = 0; if (!k) snprintf(o, n, "Player");
}

static volatile u32 vblanks; // screen refreshes so far, 60 a second
static void on_vblank(void) { vblanks++; }

static void put_sprites(OamState *o, const Layer *l)
{
    int id = 0, mat = 0; u16 *g = o == &oamSub ? SPRITE_GFX_SUB : SPRITE_GFX;
    for (int pass = 1; pass >= 0; pass--) for (int i = 0; i < l->n; i++) { // the ones in front come first
        const Spr *s = &l->s[i]; if (!!(s->flags & SF_FRONT) != pass) continue; int w = spr_table[s->shape].w, h = spr_table[s->shape].h, turned = (s->ang & 1023) || s->sx != 256 || s->sy != 256; if (turned && mat >= 32) turned = 0;
        int x = s->x - (turned ? w : w / 2), y = s->y - (turned ? h : h / 2); if (x <= -128 || x >= 256 || y <= -64 || y >= 192) continue;
        SpriteSize z = w == 8 ? SpriteSize_8x8 : w == 16 ? h == 16 ? SpriteSize_16x16 : SpriteSize_16x32 : h == 32 ? SpriteSize_64x32 : SpriteSize_64x64;
        if (turned) oamRotateScale(o, mat, -s->ang * 32, 65536 / s->sx, 65536 / s->sy);
        oamSet(o, id, x, y, pass ? 0 : 1, s->pal, z, SpriteColorFormat_16Color, g + spr_table[s->shape].tile * 16, turned ? mat : -1, turned, false, false, false, false);
        o->oamMemory[id].blendMode = s->flags & SF_BLEND ? OBJMODE_BLENDED : OBJMODE_NORMAL; if (turned) mat++;
        id++;
    }
    for (; id < 128; id++) o->oamMemory[id].attribute[0] = ATTR0_DISABLED;
}

int main(void)
{
#ifdef PROFILE
    tickInit();
#endif
    videoSetMode(MODE_5_2D); videoSetModeSub(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG); vramSetBankB(VRAM_B_MAIN_BG_0x06020000); dmaFillWords(0, (void *)0x06020000, 128 * 1024); vramSetBankC(VRAM_C_SUB_BG); vramSetBankE(VRAM_E_MAIN_SPRITE); vramSetBankD(VRAM_D_SUB_SPRITE);
    dmaFillWords(0, BG_GFX, 128 * 1024); dmaFillWords(0, BG_GFX_SUB, 128 * 1024);
    int top = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 2, 0), bot = bgInitSub(3, BgType_Bmp16, BgSize_B16_256x256, 2, 0);
    int foe = bgInit(2, BgType_Bmp16, BgSize_B16_256x256, 8, 0); bgSetPriority(foe, 2); bgHide(foe); int foe_on = 0;
    int sc[2] = {bgInit(1, BgType_Text4bpp, BgSize_T_256x256, 14, 0), bgInitSub(1, BgType_Text4bpp, BgSize_T_256x256, 14, 0)}, fg[2] = {bgInit(0, BgType_Text4bpp, BgSize_T_256x256, 15, 0), bgInitSub(0, BgType_Text4bpp, BgSize_T_256x256, 15, 0)};
    bgSetPriority(top, 0); bgSetPriority(bot, 0); for (int i = 0; i < 2; i++) { bgSetPriority(sc[i], 3); bgSetPriority(fg[i], 2); bgHide(fg[i]); }
    lcdMainOnTop(); soundEnable();
    have_fat = fatInitDefault();
    game_init((u32)time(NULL) * 2654435761u ^ 0x9E3779B9u);

    static Layer L[2]; static int shown[2] = {-1, -1};
    OamState *oam[2] = {&oamMain, &oamSub};
    for (int i = 0; i < 2; i++) {
        oamInit(oam[i], SpriteMapping_1D_32, false); u16 *g = i ? SPRITE_GFX_SUB : SPRITE_GFX, *m = bgGetMapPtr(fg[i]); DC_FlushRange(art_sprites, z_sprites_full); dmaCopyWords(3, art_sprites, g, z_sprites_full); dmaCopyWords(3, spr_pal, i ? SPRITE_PALETTE_SUB : SPRITE_PALETTE, spr_pal_size);
        for (int k = 0; k < 1024; k++) m[k] = BG_FOG + (k / 32 % 8) * 16 + k % 16 | 15 << 12;
    }
    static const struct { u32 nds, game; } map[] = {
        {KEY_A, BTN_A}, {KEY_B, BTN_B}, {KEY_X, BTN_X}, {KEY_Y, BTN_Y}, {KEY_L, BTN_L}, {KEY_R, BTN_R}, {KEY_START, BTN_START},
        {KEY_SELECT, BTN_SELECT}, {KEY_UP, BTN_UP}, {KEY_DOWN, BTN_DOWN}, {KEY_LEFT, BTN_LEFT}, {KEY_RIGHT, BTN_RIGHT}};
    irqSet(IRQ_VBLANK, on_vblank); irqEnable(IRQ_VBLANK);
    u32 last = vblanks; int behind = 1;
    while (pmMainLoop()) {
        // the logic runs at 60 steps a second even when drawing takes two frames
#ifdef PROFILE
        u32 t0 = tickGetCount();
#endif
        for (int k = 0; k < behind; k++) {
            scanKeys(); u32 down = keysDown(), held = keysHeld(); Input in = {0};
            for (unsigned i = 0; i < sizeof map / sizeof *map; i++) { if (down & map[i].nds) in.pressed |= map[i].game; if (held & map[i].nds) in.held |= map[i].game; }
            if (held & KEY_TOUCH) { touchPosition t; touchRead(&t); if (t.rawx || t.rawy) { in.touching = 1; in.tx = t.px; in.ty = t.py; } }
            game_update(&in);
        }
#ifdef PROFILE
        u32 t1 = tickGetCount();
#endif
        int drawn = game_render(frame_top, frame_bot);
#ifdef PROFILE
        u32 t2 = tickGetCount();
#endif
        game_layers(0, &L[0]); game_layers(1, &L[1]); for (int i = 0; i < 2; i++) put_sprites(oam[i], &L[i]);
        if (L[0].foe_new) DC_FlushRange(foe_px, sizeof foe_px);
        if (drawn & 1) DC_FlushRange(frame_top, sizeof frame_top);
        if (drawn & 2) DC_FlushRange(frame_bot, sizeof frame_bot);
        DC_FlushRange(L, sizeof L);
#ifdef PROFILE
        static u32 t4, t5; static u32 n, sum[4], top_[4]; static char line[80]; u32 t3 = tickGetCount(), part[4] = {t1 - t0, t2 - t1, t3 - t2, t5 - t4}; // logic, drawing, light and sprites, copying (of the frame before)
        for (int i = 0; i < 4; i++) { sum[i] += part[i]; if (part[i] > top_[i]) top_[i] = part[i]; }
        if (++n == 64) { sprintf(line, "u%lu/%lu r%lu/%lu l%lu/%lu c%lu/%lu f%d", sum[0] * 191 / 6400, top_[0] * 191 / 100, sum[1] * 191 / 6400, top_[1] * 191 / 100, sum[2] * 191 / 6400, top_[2] * 191 / 100, sum[3] * 191 / 6400, top_[3] * 191 / 100, behind); n = 0; for (int i = 0; i < 4; i++) sum[i] = top_[i] = 0; }
#endif
        swiWaitForVBlank();
#ifdef PROFILE
        t4 = tickGetCount(); if (drawn & 1) { g_clip(0, 256, 0, 192); g_fill(frame_top, 0, 182, 256, 10, 0x8000); g_text(frame_top, 1, 183, line, 0xFFFF, 1); DC_FlushRange(frame_top + 180 * 256, 12 * 512); }
#endif
        if (L[0].foe) { // hardware zoom around the point at the table; the picture lies at 40, 20 in its bitmap
            Layer *l = &L[0]; int s = isin(l->foe_ang), c = icos(l->foe_ang), a = c * 256 / l->foe_sx, b = s * 256 / l->foe_sx, e = -s * 256 / l->foe_sy, d = c * 256 / l->foe_sy, x = l->foe_x, y = l->foe_y + game_shake;
            REG_BG2PA = a; REG_BG2PB = b; REG_BG2PC = e; REG_BG2PD = d; REG_BG2X = ((40 + FOE_PX) << 8) - a * x - b * y; REG_BG2Y = ((20 + FOE_PY) << 8) - e * x - d * y;
            if (l->foe_new) for (int k = 0; k < FOE_H; k++) dmaCopyWords(3, foe_px + k * FOE_W, (u16 *)0x06020000 + (20 + k) * 256 + 40, FOE_W * 2);
        }
        if (foe_on != L[0].foe) { foe_on = L[0].foe; if (foe_on) bgShow(foe); else bgHide(foe); }
        for (int i = 0; i < 2; i++) {
            Layer *l = &L[i];
            if (shown[i] != l->bg) { // it is dark right now, so nobody sees the tiles change
                const u8 *z = look_scene(i, l->bg); int n = z[0] | z[1] << 8; u8 *v = (u8 *)(i ? BG_GFX_SUB : BG_GFX); DC_FlushRange(z, BG_HEAD + 1536 + n * 32);
                dmaCopyWords(3, z + BG_HEAD, bgGetMapPtr(sc[i]), 1536); dmaCopyWords(3, z + BG_HEAD + 1536, v + BG_BLANK * 32, n * 32);
                if (l->fog) { DC_FlushRange(fog_tiles, fog_tiles_size); dmaCopyWords(3, fog_tiles, v + BG_FOG * 32, fog_tiles_size); bgShow(fg[i]); } else bgHide(fg[i]);
                vu16 *c = i ? &REG_BLDCNT_SUB : &REG_BLDCNT, *a = i ? &REG_BLDALPHA_SUB : &REG_BLDALPHA; *c = BLEND_ALPHA | (l->fog ? BLEND_SRC_BG0 : 0) | BLEND_DST_BG1 | BLEND_DST_BG2 | BLEND_DST_BACKDROP; *a = l->fog ? 6 | 15 << 8 : 0 | 8 << 8; shown[i] = l->bg;
            }
            bgSetScroll(fg[i], l->fog_x, l->fog_y); bgSetScroll(sc[i], 0, i ? 0 : game_shake / 2);
            dmaCopyWords(3, l->pal, i ? BG_PALETTE_SUB : BG_PALETTE, 512); oamUpdate(oam[i]);
        }
        bgSetScroll(top, -L[0].slide_x, game_shake - L[0].slide_y); bgSetScroll(bot, -L[1].slide_x, -L[1].slide_y); bgUpdate();
        if (drawn & 1) dmaCopyWords(3, frame_top, bgGetGfxPtr(top), sizeof frame_top);
        if (drawn & 2) dmaCopyWords(3, frame_bot, bgGetGfxPtr(bot), sizeof frame_bot);
#ifdef PROFILE
        t5 = tickGetCount();
#endif
        u32 now = vblanks; behind = now - last; last = now;
        if (behind < 1) behind = 1;
        if (behind > 4) behind = 4;
    }
    return 0;
}
