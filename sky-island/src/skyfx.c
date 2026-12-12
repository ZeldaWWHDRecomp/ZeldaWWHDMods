/* SPDX-License-Identifier: MPL-2.0
 * sky-fx: the stars of the sky island. Room numbers are set when it is built: STARS_ROOM, DRIFT_ROOM, NIGHT_ROOM, LAMP_ROOM (make CFLAGS+=-D...).
 * The star room's model is drawn only at night and its colour follows the hour; the
 * room of drifting banks and mist takes the colour of the hour too. Room numbers come from the manifest's option
 * "rooms" (stars, drift); the stage is the package's (its game name starts with Z). Hook: the game's setLightTevColorType,
 * which every room model passes once per frame before it is drawn (daBg_c::draw). */
#include "wwhd_guest.h"
#include "wwhd/functions.h"
#include "wwhd/data.h"
#include "wwhd/bindings.h"
#ifndef STARS_ROOM
#define STARS_ROOM 4
#endif
#ifndef STAGES
#define STAGES "Zdejbnc"      /* the island's stages by their game names (tools/stagename.py PACKAGE STAGE...), joined: "ZaaaaaaZbbbbbb" */
#endif
static int our_stage(const char* st) { const char* s = STAGES; int i; for (; *s; s += 7) { for (i = 0; i < 7 && s[i] == st[i]; i++) ; if (i == 7 && st[7] == 0) return 1; } return 0; }
#ifndef LAMP_ROOM
#define LAMP_ROOM 99            /* the design helper's lantern glass (lambert92_v copies): warm at night */
#endif
#ifndef LAMP_RGB
#define LAMP_RGB 255, 176, 74   /* #ffb04a */
#endif
#ifndef NIGHT_ROOM
#define NIGHT_ROOM 99
#endif
#ifndef DRIFT_ROOM
#define DRIFT_ROOM 3
#endif
static f32 clamp01(f32 x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static f32 ramp(f32 x, f32 a, f32 b) { f32 t = clamp01((x - a) / (b - a)); return t * t * (3 - 2 * t); }
typedef struct { f32 h, r, g, b; } Key;
/* the drift room's colour through the day (hour, rgb 0..255): cold white by day, rose and gold at dusk, slate blue at night */
static const Key DRIFT[] = {{0, 70, 92, 140}, {4.5f, 70, 92, 140}, {6, 200, 170, 190}, {7.5f, 235, 240, 255}, {16, 235, 240, 255}, {17.5f, 255, 214, 190}, {18.6f, 190, 150, 175}, {19.6f, 70, 92, 140}, {24, 70, 92, 140}};
static void at_hour(const Key* k, int n, f32 h, s16* out) { int i; for (i = 0; i < n - 1; i++) if (h <= k[i + 1].h) { f32 t = (h - k[i].h) / (k[i + 1].h - k[i].h + 1e-6f); out[0] = (s16)(k[i].r + (k[i + 1].r - k[i].r) * t); out[1] = (s16)(k[i].g + (k[i + 1].g - k[i].g) * t); out[2] = (s16)(k[i].b + (k[i + 1].b - k[i].b) * t); return; } }
static void colour(u32 tev, s16 r, s16 g, s16 b) { volatile s16* c = (volatile s16*)(tev + 0x90); volatile u8* k = (volatile u8*)(tev + 0x98); c[0] = r; c[1] = g; c[2] = b; k[0] = (u8)r; k[1] = (u8)g; k[2] = (u8)b; }
#ifndef SNOW_MAX
#define SNOW_MAX 90
#endif
/* fewer flakes: the game's snow area asks for up to 250 flakes in a ball of 5.5 m round the camera (d_a_kytag00, dKyr_snow_move); the island keeps
 * at most SNOW_MAX, as many as the Frost Gate shows near its rim. Set after the tag's own step, before the snow moves. */
WWHD_HOOK_RETURN(WWHD_ADDR_daKytag00_Execute, sky_snow, (void* tag)) {
    u32 p = (u32)wwhd_play_get(), e = wwhd_dKy_getEnvlight(); volatile s32* n; (void)tag;
    if (!p || !e || !our_stage((const char*)(p + 0x5134))) return;
    n = (volatile s32*)(e + 0xA4C); if (*n > SNOW_MAX) *n = SNOW_MAX;
}
static f32 night_of(f32 h) { return h > 12 ? ramp(h, 18.4f, 19.6f) : 1 - ramp(h, 4.4f, 5.6f); }      /* 0 by day, 1 by night */
static int shown(int room, f32 n) { return room == DRIFT_ROOM ? n < .3f : room == NIGHT_ROOM ? n >= .3f : room == STARS_ROOM ? n > .02f : 1; }
static void place(u32 m, f32 s) { volatile f32* M = (volatile f32*)(m + 0xC8); M[0] = s; M[1] = 0; M[2] = 0; M[3] = 0; M[4] = 0; M[5] = s; M[6] = 0; M[7] = 0; M[8] = 0; M[9] = 0; M[10] = s; M[11] = 0; }
/* before a room draws (daBg_c::draw), the rooms shown only by day or by night get their scale for this very frame: a room that is just
 * created or reloaded (a stage change, Link's room changing) must not show its night or day twin for one frame */
WWHD_HOOK(WWHD_ADDR_daBg_Draw, sky_bg, (void* bg)) {
    u32 a = (u32)bg, p = (u32)wwhd_play_get(), e = wwhd_dKy_getEnvlight(); int room, i; f32 n;
    if (!a || !p || !e || !our_stage((const char*)(p + 0x5134))) return;
    room = (int)(*(volatile u32*)(a + 0xB0) & 0xFF); if (room != STARS_ROOM && room != DRIFT_ROOM && room != NIGHT_ROOM) return;
    n = night_of(*(volatile f32*)(e + 0x1020) / 15.0f);
    for (i = 0; i < 4; i++) { u32 m = *(volatile u32*)(a + 0x3B4 + 0x14 * i); if (m) place(m, shown(room, n) ? 1.0f : 0.0f); }
}
WWHD_HOOK(WWHD_ADDR_dScnKy_env_light_c_setLightTevColorType, sky_tev, (void* env, void* model, void* tev)) {
    u32 t = (u32)tev, m = (u32)model, p = (u32)wwhd_play_get(), e; const char* st; int room; f32 h, n; s16 c[3];
    if (!p || !m) return;
    st = (const char*)(p + 0x5134); if (!our_stage(st)) return;                     /* never the dungeon or another package's stage */
    room = *(volatile s8*)(t + 0xB9); e = (u32)env; h = *(volatile f32*)(e + 0x1020) / 15.0f;
    if (room == LAMP_ROOM) {
        static const s16 L[3] = {LAMP_RGB}; f32 k = h > 12 ? ramp(h, 17.8f, 19.0f) : 1 - ramp(h, 5.0f, 6.2f);   /* lit from dusk to dawn */
        colour(t, (s16)(L[0] * k), (s16)(L[1] * k), (s16)(L[2] * k)); return;
    }
    if (room != STARS_ROOM && room != DRIFT_ROOM && room != NIGHT_ROOM) {
#ifdef DUSK
        /* evening without sand: the room's colours drawn towards a cold lilac white between 15:30 and 19:30 */
        f32 w = ramp(h, 15.5f, 17.0f) * (1 - ramp(h, 19.0f, 19.9f)); volatile s16* c0 = (volatile s16*)(t + 0x90); volatile u8* k0 = (volatile u8*)(t + 0x98);
        static const s16 CC[3] = {205, 205, 235}, KK[3] = {120, 118, 160};
        if (w > 0) { int j; for (j = 0; j < 3; j++) { c0[j] = (s16)(c0[j] + (CC[j] - c0[j]) * w); k0[j] = (u8)(k0[j] + (KK[j] - k0[j]) * w); } }
#endif
#ifdef DEBUGLOG
        { static u32 n; if (room == 0 && ++n % 300 == 1) { volatile s16* c0 = (volatile s16*)(t + 0x90); volatile u8* k0 = (volatile u8*)(t + 0x98); char b[96]; int i = 0, j, v; const char* p = "fx c0k0 h"; while (*p) b[i++] = *p++;
          v = (int)(h * 10); b[i++] = ' '; b[i++] = (char)('0' + v / 100 % 10); b[i++] = (char)('0' + v / 10 % 10); b[i++] = (char)('0' + v % 10);
          for (j = 0; j < 6; j++) { v = j < 3 ? c0[j] : k0[j - 3]; if (v < 0) v = 0; b[i++] = ' '; b[i++] = (char)('0' + v / 100 % 10); b[i++] = (char)('0' + v / 10 % 10); b[i++] = (char)('0' + v % 10); }
          b[i] = 0; wwhd_log(b); } }
#endif
        return;
    }
    n = night_of(h);
    if (room == DRIFT_ROOM) { at_hour(DRIFT, 9, h, c); colour(t, c[0], c[1], c[2]); }                 /* (its materials don't take the colour: tried) */
    place(m, shown(room, n) ? 1.0f : 0.0f);                                              /* again here, for a model the draw hook didn't see */
    if (room == STARS_ROOM) colour(t, (s16)(255 * n), (s16)(255 * n), (s16)(255 * n));
}
