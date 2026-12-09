/* SPDX-License-Identifier: MPL-2.0
 * lampwarden.c: the Rime Observatory's mini-boss, the Lampwarden (the Lamp Works, room 14; boss/miniboss/concept2.md).
 * Built into the Rime Boomerang's mod.elf like ophion.c; it acts only on the dungeon package's own SDK v3 actors
 * "lampwarden", "lw_mist", "lw_wisp1..3", "lw_glow", "lw_beacon" (room 14) and on its two switches, so the item mod alone is unchanged.
 *
 * The fight itself (entrance, two rounds, death) is in lw_fight.h; here: the places, the name card, the room's light, R5's Darknut, old saves.
 * Switch lampwarden-down already on: the wraith, its mist and wisps stay away and the shutters stay open.
 * Test options (rime-observatory config): lw_phase (start in phase 2), lw_autoplay (the director plays Link's part).
 */
#include "wwhd_guest.h"
#include "wwhd/functions.h"
#include "wwhd/bindings.h"
#include "wwhd/data.h"

int rime_logging(void);
int rime_in_dungeon(void);
void rime_stage_here(void);
#ifndef LW_NO_MUSIC   /* the Lampwarden music (assets/lw_music.rmc) */
#include "lw_music.h"
__asm__(".section .rodata.lw_music_data,\"a\",@progbits\n.balign 4\n.globl lw_music_data\nlw_music_data:\n.incbin \"../assets/lw_music.rmc\", 2052\n.previous\n");
static void music_logging(void) { om_logging = (u32)rime_logging(); }
#else
static void music_logging(void) {}
static void om_start(void) {}
static void om_entrance(void) {}
static void om_round(int n) { (void)n; }
static void om_stun(int on) { (void)on; }
static void om_away(int on) { (void)on; }
static void om_stop(u32 frames) { (void)frames; }
static void om_phase2(void) {}
static void om_victory(void) {}
static void om_step(f32 vol) { (void)vol; }
#endif

/* ---- the Lamp Works, room 14 (game units; slice-e rooms_e.py: the channel x 25.5..28.5 m, y 40..60 m, water -3.7, the
 * hall -3.5). The fight was made in R5: every place is R5's plus (OX, OZ), the heights are the same ---- */
#define ROOM 14
#define OX 200.0f
#define OZ (-1775.0f)
#define CH_X (OX + 2500.0f)            /* the channel's middle */
#define CH_Z0 (OZ - 2750.0f)        /* the glide's ends along the channel */
#define CH_Z1 (OZ - 3700.0f)
#define START_Z (OZ - 3200.0f)
#define WATER_Y (-370.0f)
#define HALL_Y (-350.0f)
#define HOVER_Y (WATER_Y + 90.0f)
#define AWAY_Y (-1500.0f)       /* under the room: parked actors */
#define SW_OPEN 61              /* hall-open: R5's D10 (to R4) opens while on */
#define SW_DOWN 62              /* lampwarden-down: D16's bars on this room's side and the chest */
#define PI 3.14159265f
#define GLIDE_SPEED 160.0f
#define WISP_X (CH_X + 130.0f)  /* P2: the wisps' middle line, their height, how far apart they hang, how far they drift */
#define WISP_Y (WATER_Y + 170.0f)
#define WISP_APART 250.0f
#define INTRO_CAMERA "Boss01"
#define INTRO_CAMERA_Y 160.0f
u32 rime_relay_floe(f32 x, f32 y, f32 z, s32 room);   /* mod.c */
static u32 registered, hud_on, pad_on;

/* ---- the game ---- */
WWHD_GAME_INFO_MEMBER(0x5B34);
WWHD_GAME_INFO_MEMBER(0x51D0);
static u32 link_actor(void) {
    u32 play = (u32)wwhd_play_get(); if (!play) return 0;
    return *(volatile u32*)(play + WWHD_GAME_INFO_OFFSET(0x5B34));
}
static int link_here(f32 out[3]) {
    u32 l = link_actor();
    if (!l || *(volatile s8*)(l + 0x326) != ROOM) return 0;
    out[0] = *(volatile f32*)(l + 0x314); out[1] = *(volatile f32*)(l + 0x318); out[2] = *(volatile f32*)(l + 0x31C);
    return 1;
}
static int event_running(void) {
    u32 play = (u32)wwhd_play_get();
    return play && *(volatile u8*)(play + WWHD_GAME_INFO_OFFSET(0x51D0) + 0xC2) != 0;
}
static u32 save_info(void) { return WWHD_GAME_DATA(0x101F84DC, u32); }
static int sw_on(int sw) { u32 i = save_info(); return i && wwhd_dSv_info_c_isSwitch(i + 0x20, sw, ROOM) != 0; }
static void sw_set(int sw, int on) {
    u32 i = save_info(); if (!i) return;
    if (on) wwhd_dSv_info_c_onSwitch(i + 0x20, sw, ROOM); else wwhd_dSv_info_c_offSwitch(i + 0x20, sw, ROOM);
}

/* ---- maths ---- */
static f32 wrap(f32 a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
static f32 sine(f32 x) {
    x = wrap(x); f32 x2 = x * x;
    return x * (1.0f - x2 / 6.0f * (1.0f - x2 / 20.0f * (1.0f - x2 / 42.0f * (1.0f - x2 / 72.0f))));
}
static f32 sqrt_f(f32 d2) {
    f32 r = d2 > 1.0f ? d2 * 0.5f : 1.0f; int k;
    if (d2 <= 0) return 0;
    for (k = 0; k < 20; k++) r = 0.5f * (r + d2 / r);
    return r;
}
static f32 yaw_to(f32 fx, f32 fz, f32 tx, f32 tz) {   /* degrees, the game's yaw (0 = +z, 90 = +x) */
    f32 dx = tx - fx, dz = tz - fz, ax = dx < 0 ? -dx : dx, az = dz < 0 ? -dz : dz, a, t;
    if (ax < 1e-3f && az < 1e-3f) return 0;
    t = ax > az ? az / ax : ax / az;
    a = t * (0.9998660f + t * t * (-0.3302995f + t * t * (0.1801410f + t * t * (-0.0851330f + t * t * 0.0208351f))));
    a = ax > az ? PI / 2 - a : a;          /* angle from +z toward +x, 0..pi/2 */
    if (dz < 0) a = PI - a;
    if (dx < 0) a = -a;
    a *= 180.0f / PI;
    return a < 0 ? a + 360.0f : a;
}

static u32 wwhd_random(void) {   /* xorshift, stirred by the game's step */
    static u32 r = 0x9E3779B9u; r ^= (u32)wwhd_logic_step(); r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r >> 3;
}
static int streq(const char* a, const char* b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
#include "lw_sfx.h"
#include "lw_fight.h"

/* ---- the name card (HUD) ---- */
static const char card1[] = "THE LAMPWARDEN";
static const char card2[] = "Keeper of the Meltwater Lamp";
static wwhd_hud_element card;   /* the HUD takes elements in the mod's own memory (static), not on the stack */
static void warn_hud(u32 list);
void ophion_hud(u32 list);
static void card_line(u32 list, const char* text, u32 bytes, f32 x, f32 y, f32 size, f32 most, u32 rgb, u32 alpha, f32 o) {   /* as Ophion's: the game's menu letters, no box, a thin dark outline; at most `most` wide */
    static const signed char at[8][2] = {{-10, 0}, {10, 0}, {0, -10}, {0, 10}, {-7, -7}, {7, -7}, {-7, 7}, {7, 7}}; int i; f32 w = wwhd_hud_text_width(WWHD_HUD_FONT_MENU, text, bytes, size); if (w > most) size *= most / w;
    card = (wwhd_hud_element){.kind = WWHD_HUD_TEXT, .anchor = WWHD_HUD_TOP_LEFT, .thickness = 1, .u1 = 1, .v1 = 1, .size = size, .text = text, .text_bytes = bytes, .image = WWHD_HUD_FONT_MENU};
    card.rgba = 0x081022u << 8 | (alpha * alpha / 255 * 3 / 5); for (i = 0; i < 8; i++) { card.x = x + (f32)at[i][0] * 0.1f * o; card.y = y + (f32)at[i][1] * 0.1f * o; wwhd_hud_emit(list, &card); }
    card.rgba = rgb | alpha; card.x = x; card.y = y; wwhd_hud_emit(list, &card);
}
static void hud(u32 list) {
    static const char h1[] = "His lantern holds him up. Strike it when the mist is gone.", h2[] = "Each flame lights the next. Put out all three with one throw."; f32 a; u32 alpha;
    ophion_hud(list); warn_hud(list);
    if (wwhd_logic_step() > cam_step + 4) return;      /* he is not there any more: no card, no hint */
    if (W.hint > 0) {
        alpha = W.hint > 165 ? (u32)(180 - W.hint) * 17u : W.hint < 20 ? (u32)W.hint * 12u : 255u;
        if (W.phase == 1) card_line(list, h1, sizeof h1 - 1, 88, 628, 24, 820, 0xE8F6FF00u, alpha, 1.8f); else card_line(list, h2, sizeof h2 - 1, 88, 628, 24, 820, 0xE8F6FF00u, alpha, 1.8f);
    }
    if (W.card_f <= 0 || W.card_f > 96 || (W.state != S_ENTER && W.state != S_CARD && W.state != S_CALM && W.state != S_GONE && W.state != S_APPEAR)) return;      /* as Ophion's: 3.2 s, softly in and out */
    a = W.card_f < 14 ? (f32)W.card_f / 14.0f : W.card_f > 80 ? (f32)(96 - W.card_f) / 16.0f : 1.0f; if (a < 0) a = 0; alpha = (u32)(a * 255.0f);
    card_line(list, card1, sizeof card1 - 1, 48, 552, 60, 440, 0xE8F6FF00u, alpha, 2.5f); card_line(list, card2, sizeof card2 - 1, 50, 622, 26, 440, 0xF0D27A00u, alpha, 1.8f);
}

/* ---- the room's light and mist (the user: "use more level effects in the boss rooms") ----
 * The game's own light functions, run from Link's step while he is in the room; everything goes back to zero when he leaves.
 * A look is what is added to the room's own light (the manifest's "lampworks"): fog distance, fog colour, the room's and the
 * actors' light. A point light ends in a hard edge, about twice its power away:
 * the wisps' reach only themselves (0.9 m), so they shine and draw no circles on the walls. Lanterns and the Great Lamp's fire are models shown and parked; the lights are point lights of the game. */
typedef struct { f32 fog0, fog1, fog[3], bg[3], act[3]; } Look;
static const Look LOOK_P1  = { 200.0f, 3800.0f, {-2, -2, 0}, {-26, -24, -14}, {-14, -12, -6}};
static const Look LOOK_P2  = { 300.0f, 4500.0f, {-8, -14, -22}, {-7, -5, 2}, {6, 9, 16}};
static const Look LOOK_GLOOM = {100.0f, 2600.0f, {-45, -75, -125}, {-80, -80, -76}, {-46, -46, -42}};   /* the lamps out: only shapes */
static const Look LOOK_WON = {1200.0f, 11000.0f, {8, 5, -4}, {14, 6, -14}, {12, 8, 0}};
#define ROOM_OX (OX + 2500.0f)   /* the effect models' origin: rooms_e.py's (27, 50, -3.5) m */
#define ROOM_OZ (-5000.0f)
typedef struct { f32 pos[3]; s16 colour[4]; f32 power, fluct; s32 index; f32 hd; } PointLight;   /* LIGHT_INFLUENCE, 0x24 bytes */
enum { PL_LAMP0, PL_LAMP7 = PL_LAMP0 + 7, PL_LANTERN, PL_WISP0, PL_WISP1, PL_WISP2, PL_BEACON, PL_N };
static struct {
    Look now; u32 on, lit[PL_N], won; f32 k, t; s32 haze; wwhd_actor_handle glow, lens, h;
} A;
static PointLight pl[PL_N];
_Static_assert(sizeof(PointLight) == 0x24, "LIGHT_INFLUENCE");

static int light_listed(int i) {   /* still in the game's list? (a new scene clears it) */
    u32 env = wwhd_dKy_getEnvlight(); s32 n = pl[i].index < 0 ? -pl[i].index : pl[i].index;
    return env && n >= 1 && n <= 200 && *(volatile u32*)(env + 0x470 + 4 * (u32)(n - 1)) == (u32)&pl[i];
}
static void light(int i, int on, f32 x, f32 y, f32 z, int r, int g, int b, f32 power) {
    if (!on) { if (pl[i].index && light_listed(i)) wwhd_dKy_plight_cut((u32)&pl[i]); pl[i].index = 0; return; }
    pl[i].pos[0] = x; pl[i].pos[1] = y; pl[i].pos[2] = z; pl[i].colour[0] = (s16)r; pl[i].colour[1] = (s16)g; pl[i].colour[2] = (s16)b; pl[i].colour[3] = 255;
    pl[i].power = power; pl[i].fluct = 0.0f;
    if (!pl[i].index || !light_listed(i)) { pl[i].index = 0; wwhd_dKy_plight_set((u32)&pl[i]); }
}
static void look_apply(void) {
    const Look* l = &A.now;
    wwhd_dKy_fog_startendz_set(l->fog0, l->fog1, A.k);
    wwhd_dKy_addcol_fog_set((s32)l->fog[0], (s32)l->fog[1], (s32)l->fog[2], A.k);
    wwhd_dKy_bg_addcol_amb_set((s32)(l->bg[0] * 0.5f), (s32)(l->bg[1] * 0.5f), (s32)(l->bg[2] * 0.5f), A.k);
    wwhd_dKy_bg_addcol_dif_set((s32)l->bg[0], (s32)l->bg[1], (s32)l->bg[2], A.k);
    wwhd_dKy_actor_addcol_amb_set((s32)(l->act[0] * 0.5f), (s32)(l->act[1] * 0.5f), (s32)(l->act[2] * 0.5f), A.k);
    wwhd_dKy_actor_addcol_dif_set((s32)l->act[0], (s32)l->act[1], (s32)l->act[2], A.k);
}
static void show(wwhd_actor_handle* h, const char* id, int on, f32 dx, f32 dy, f32 dz) {
    if (!*h) *h = wwhd_actor_find(id);
    if (*h) wwhd_actor_set_position(*h, ROOM_OX + dx, on ? HALL_Y + dy : AWAY_Y, ROOM_OZ + dz);
}
/* The dungeon's Rime Boomerang comes with his chest. Its area switch (43, "gift", 0.9 m before the chest) can be crossed in the fight as well: until he is beaten it is cleared again and
 * gives nothing. Afterwards this looks at the place itself, so that it comes whether or not the area switch fires a second time, also for who stands there when he dies.
 * Why it matters in the fight: with a mod's item the port opens a caption and takes every button and the stick until A or B is pressed, while the game goes on (counted fight c3_late_2 was
 * lost by that) */
#define SW_GIFT 43
#define GIFT_X 1340.0f
#define GIFT_Z (-5000.0f)
int lampwarden_gives(void) { return sw_on(SW_DOWN) && !event_running(); }
static void gift_step(void) {
    f32 lk[3], dx, dz; if (!W.h || wwhd_logic_step() > cam_step + 2 || !link_here(lk)) return;      /* his actor runs only in the Lamp Works */
    rime_stage_here();
    if (!sw_on(SW_DOWN)) { if (sw_on(SW_GIFT)) { sw_set(SW_GIFT, 0); say("lampwarden: the gift's place crossed before he is beaten: nothing yet"); } return; }
    dx = lk[0] - GIFT_X; dz = lk[2] - GIFT_Z; if (!sw_on(SW_GIFT) && W.state == S_DONE && !event_running() && dx * dx + dz * dz < 110.0f * 110.0f && lk[1] < HALL_Y + 100.0f) { sw_set(SW_GIFT, 1); say("lampwarden: at the chest: the gift's switch on"); }
}

static void stars(int lit) {   /* the burning stars in the hanging lamps: one model with a bone for each, scaled by how bright it burns */
    static wwhd_bone_pose b[LAMPS]; static u32 bone[LAMPS], had; static char n[6] = "star0"; int i, any = 0;
    if (!A.glow) { A.glow = wwhd_actor_find("lw_glow"); had = 0; } if (!A.glow) return;
    if (!had) { had = 1; for (i = 0; i < LAMPS; i++) { n[4] = (char)('0' + i); bone[i] = wwhd_actor_bone(A.glow, n); } if (!bone[0]) say("lampwarden: the stars have no bones"); }
    for (i = 0; i < LAMPS; i++) { f32 k = L.k[i] * (1.0f + 0.5f * (L.burst > 0 ? L.burst : 0)) * (W.state == S_ENTER || L.flick[i] ? 1.7f : 1.0f); if (k > 0) any = 1; b[i] = (wwhd_bone_pose){.bone = bone[i], .flags = WWHD_BONE_SCALE | WWHD_BONE_ROTATE | WWHD_BONE_REPLACE, .weight = 1.0f, .rotation = {0, 0, 0, 1}, .scale = k}; }
    wwhd_actor_set_position(A.glow, ROOM_OX, any ? HALL_Y : AWAY_Y, ROOM_OZ); if (bone[0] && any) wwhd_actor_pose(A.glow, b, LAMPS); (void)lit;
}
static void atmosphere(void) {
    const f32 dt = 1.0f / 30.0f;
    f32 lk[3]; f32 *a, *b; const Look* to; int i, here, dark, won, lamps;
    static wwhd_actor_state_v1 st;   /* the service takes buffers in the mod's own memory only */
    st.size = sizeof st; st.version = 1;
    here = W.h && wwhd_actor_get(W.h, &st) && link_here(lk);
    if (!here) {
        if (!A.on) return;
        for (i = 0; i < PL_N; i++) light(i, 0, 0, 0, 0, 0, 0, 0, 0);   /* at once: they would light R5 too */
        if (A.k > 0) { A.k -= dt * 5.0f; if (A.k < 0) A.k = 0; look_apply(); if (A.k > 0) return; }
        { u32 env = wwhd_dKy_getEnvlight(); if (env) *(volatile s32*)(env + 0xA80) = 0; } A.haze = 0;
        A.on = 0; A.glow = A.lens = 0; say("lampwarden: the room's light given back");
        return;
    }
    won = W.state == S_DONE || (W.state == S_DEATH && W.f > 70);   /* the first of the three lights is in the Great Lamp */
    dark = !won && (W.phase == 2 || (W.state == S_HAT && W.f > 40));
    to = won ? &LOOK_WON : dark ? &LOOK_P2 : &LOOK_P1;
    if (A.h != W.h) { A.h = W.h; A.glow = A.lens = 0; }
    if (!A.on) { A.on = 1; A.k = 0; A.t = 0; A.now = *to; A.won = (u32)won; say_i("lampwarden: the room's light taken; won", won); }
    A.t += dt; A.k += dt * 1.5f; if (A.k > 1) A.k = 1;
    a = (f32*)&A.now; b = (f32*)to;
    {   /* as many of the lamps burn, so light is the room; in the fight it only dims a little while he is away */
        const f32* g = (const f32*)&LOOK_GLOOM; f32 m = 0, w; for (i = 0; i < LAMPS; i++) m += L.k[i] > 1 ? 1 : L.k[i]; w = W.state == S_ENTER ? 1.0f - m / (f32)LAMPS : W.state == S_VANISH || W.state == S_GONE ? 0.35f : 0; if (won) w = 0;
        W.gloom = W.gloom > w && W.state == S_ENTER && L.burst > 0.8f ? w : W.gloom + (w - W.gloom) * 0.12f;
        for (i = 0; i < (int)(sizeof(Look) / sizeof(f32)); i++) { f32 v = b[i] + (g[i] - b[i]) * W.gloom; if (L.burst > 0.8f) a[i] = v; else a[i] += (v - a[i]) * dt * (won ? 3.0f : W.gloom > 0 ? 8.0f : 2.2f); }
    }
    look_apply();
    /* the lanterns: they flicker out as it splits; they and the Great Lamp burn again when it has fallen */
    lamps = won ? 1 : W.state == S_HAT && W.f > 40 && W.f < 60 ? (W.f >> 1 & 1) == 0 : !dark; lamps_step(lamps);
    stars(lamps);
    show(&A.lens, "lw_beacon", won, 0, 0, 0);
    for (i = 0; i < 8; i++) {   /* a small warm pool round each lantern (rooms_e.py HANG) */
        f32 b = L.k[i] * (1.0f + 1.2f * (L.burst > 0 ? L.burst : 0));
        light(PL_LAMP0 + i, b > 0.02f, (f32)LAMP_AT[i][0], 40.0f, (f32)LAMP_AT[i][1], (int)((won ? 52 : 36) * b), (int)((won ? 37 : 24) * b), (int)((won ? 16 : 9) * b), won ? 560.0f : 430.0f);
    }
    {   /* the game's own drifting haze (the weather tags' "moya"): more of it in P2, none when the light is back */
        u32 env = wwhd_dKy_getEnvlight(); s32 want = won ? 0 : dark ? 30 : 16;
        if (env) { *(volatile u8*)(env + 0xA7D) = 2; if (((u32)(A.t * 30.0f) & 3) == 0) A.haze += A.haze < want ? 1 : A.haze > want ? -1 : 0; *(volatile s32*)(env + 0xA80) = A.haze; }
    }
    {   /* his lantern: it swells as the warning of the thrown light; the mist drowns it; gone while the light is out */
        f32 p[3], up = W.state == S_CAST && W.f < CAST_OUT ? (f32)W.f / (f32)CAST_OUT : 0; int on = W.phase == 1 && W.state >= S_ENTER && W.state < S_HAT && !mist_thick() && W.fs[0] != F_LIGHT;
        if (on) at_point(LWP_LANTERN, p); else p[0] = p[1] = p[2] = 0;
        light(PL_LANTERN, on, p[0] - 40.0f, p[1], p[2], 72 + (int)(70 * up), 50 + (int)(48 * up), 22 + (int)(20 * up), 300.0f + 160.0f * up);
    }
    for (i = 0; i < 3; i++) {
        int s = W.fs[i], on = s == F_LIGHT || s == F_SENT || s == F_ROW || s == F_SWELL || s == F_DIVE || s == F_HOME || s == F_SOUL;
        light(PL_WISP0 + i, on, W.at[i][0] - 30.0f, W.at[i][1] + 30.0f, W.at[i][2], 60, 60, 56, 45.0f);
    }
    light(PL_BEACON, won, ROOM_OX + 500.0f - 260.0f, 120.0f, ROOM_OZ, 44, 33, 14, 2300.0f);
}

static void quiet_create(wwhd_actor_handle h, void* d, u32 r) { (void)d; (void)r; wwhd_actor_set_position(h, CH_X, AWAY_Y, START_Z); }
static void quiet_execute(wwhd_actor_handle h, void* d, f32 dt) { (void)h; (void)d; (void)dt; }
static void wisp_execute(wwhd_actor_handle h, void* d, f32 dt) { int k = wisp_index(h); (void)d; (void)dt; if (k >= 0) attention(h, &W.fadr[k], 0); }   /* the target is always the Lampwarden's (look_at_head), never one of three */

static const wwhd_actor_behavior_v1 warden_b = {32, 1, 0, warden_create, warden_execute, warden_draw, 0, warden_hit};
static const wwhd_actor_behavior_v1 wisp_b = {32, 1, 0, quiet_create, wisp_execute, 0, 0, wisp_hit};
static const wwhd_actor_behavior_v1 marks_b = {32, 1, 0, marks_create, marks_execute, 0, 0, 0};
static const wwhd_actor_behavior_v1 mist_b = {32, 1, 0, quiet_create, quiet_execute, 0, 0, 0};

/* ---- R5's Darknut ----
 * D16 stays barred until he falls, and Link can't leave R5 before. The water beside the hall (the channel, x 2350 .. 2650, and the plunge
 * pool) is closed to him the game's way: by the room's collision, walls of the game's object-only class (col_objects: Link, the camera,
 * arrows, bombs, the boomerang and the hook pass them) on the water's edges (tools/enemy_walls.py). His blows, falls and getting up are all
 * the game's own (d_a_tn, c_damagereaction): nothing here moves him while he is down or getting up.
 * (until 0.5.1 he was pushed back 0.35 m off the water after every step, and lifted to the floor's height when that moved him: a Darknut
 * knocked over carries his body 1.25 m under his position (the knock-down pivot, damagereaction mPivot.y -125), so the lift held him lying
 * in the air, knocked on toward the wall step after step, never landing and never getting up (the user's u208).) */
#define TN_DR 0x590                         /* tn_class mDamageReaction */
#define DR_MODE (TN_DR + 0x004)             /* s16 */
#define DR_ACTION (TN_DR + 0x006)           /* s16: 11 getting up (hukki), 20 the fall's end (fail), 21 lava, 22 water (no step of d_a_tn's) */
#define DR_KNOCKED (TN_DR + 0x4BC)          /* s16: 1 knocked over, 0 upright */
typedef struct { s32 out, water; } Net;
static int link_in(int room, f32 out[3]) {
    u32 l = link_actor(); if (!l || *(volatile s8*)(l + 0x326) != room) return 0;
    out[0] = *(volatile f32*)(l + 0x314); out[1] = *(volatile f32*)(l + 0x318); out[2] = *(volatile f32*)(l + 0x31C); return 1;
}
/* the last resort, for an upright Darknut only: back to his place (home) when he has been outside the hall for out_n steps. (Until 0.5.1 also
 * when he had not moved for 25 s while Link was in the room: with the walls he can't leave the hall, and a Darknut that waits at the water
 * while Link is across it is the game's own; the user's u208 log shows the jump it made.) */
static void net_step(Net* n, u32 a, int out, int out_n, const char* what, f32 y) {
    volatile f32 *home = (volatile f32*)(a + 0x2EC), *old = (volatile f32*)(a + 0x300), *pos = (volatile f32*)(a + 0x314), *speed = (volatile f32*)(a + 0x33C);
    n->out = out ? n->out + 1 : 0;
    if (n->out < out_n) return;
    wwhd_log(what); wwhd_log_int("  x", (s32)pos[0]); wwhd_log_int("  y", (s32)pos[1]); wwhd_log_int("  z", (s32)pos[2]);
    pos[0] = old[0] = home[0]; pos[1] = old[1] = y; pos[2] = old[2] = home[2]; speed[0] = speed[1] = speed[2] = 0; *(volatile f32*)(a + 0x370) = 0; n->out = 0;
}
void r5_darknut_step(u32 a) {
    volatile f32 *home = (volatile f32*)(a + 0x2EC), *pos = (volatile f32*)(a + 0x314);
    static Net n; f32 lk[3]; int out; s16 act;
    if (*(volatile s8*)(a + 0x326) != 5 || home[0] < 2090.0f || home[0] > 2110.0f || home[2] < -3810.0f || home[2] > -3790.0f || !rime_in_dungeon()) return;
    /* the net: D16 waits for him, so he must never be where nobody can fight him, whatever brought him there. Not while he is dead, frozen or in an event */
    if (*(volatile s8*)(a + 0x3A1) <= 0 || *(volatile s16*)(a + 0x1682) != 0 || event_running() || !link_in(5, lk)) { n.out = n.water = 0; return; }
    act = *(volatile s16*)(a + DR_ACTION);
    if (*(volatile s16*)(a + DR_KNOCKED) != 0 || act == 11 || act == 20 || act == 21 || act == 22) {
        /* down, getting up or falling: the game's. Only a Darknut lying in water (22: the game puts its splash there and d_a_tn has no step for
         * it, so he would lie there for good) ends as the game ends a fall: his fall's end (fail: he vanishes, his item, his switch) */
        n.out = 0;
        if (act == 22 && ++n.water >= 90) {
            wwhd_log_int("rime: R5's Darknut lay in the water 3 s: the game's fall's end (fail)", (s32)pos[1]);
            *(volatile s8*)(a + 0x3A1) = 0; *(volatile s16*)(a + DR_ACTION) = 20; *(volatile s16*)(a + DR_MODE) = 0; n.water = 0;
        }
        return;
    }
    n.water = 0;
    /* the hall: floor -350, x 1100 .. 2350, z -4000 .. -2410, no floor in the south-west corner */
    out = pos[0] < 1105.0f || pos[0] > 2345.0f || pos[2] < -3995.0f || pos[2] > -2415.0f || (pos[0] < 1480.0f && pos[2] > -2640.0f) || pos[1] < HALL_Y - 60.0f || pos[1] > HALL_Y + 100.0f
        || (pos[0] < 1800.0f && pos[2] > -3350.0f && pos[2] < -2638.0f);   /* the plunge pool */
    net_step(&n, a, out, 60, "rime: R5's Darknut back at his post: he was outside the hall", HALL_Y);
}
/* R3's three ChuChus: D3, the room's only door, waits for them. While the water is in (switch gallery-drain, 38, off) one that fell into a trench floats at
 * about y -949 in its middle, where a swimming Link has no sword: after 4 s it goes back to its place. With the water out the trench is dry and has stairs. */
void r3_chuchu_step(u32 a) {
    static s16 low[3]; static const s16 at[3][2] = {{-1810, -1245}, {-1252, -1888}, {-2029, -2694}};
    volatile f32 *home = (volatile f32*)(a + 0x2EC), *old = (volatile f32*)(a + 0x300), *pos = (volatile f32*)(a + 0x314), *speed = (volatile f32*)(a + 0x33C); int i;
    if (*(volatile s8*)(a + 0x326) != 3 || !rime_in_dungeon()) return;
    for (i = 0; i < 3; i++) if (home[0] - (f32)at[i][0] < 10.0f && (f32)at[i][0] - home[0] < 10.0f && home[2] - (f32)at[i][1] < 10.0f && (f32)at[i][1] - home[2] < 10.0f) break;
    if (i == 3) return;
    if (pos[1] > -925.0f || *(volatile s8*)(a + 0x3A1) <= 0 || *(volatile s16*)(a + 0x932) != 0 || sw_on(38)) { low[i] = 0; return; }
    if (++low[i] < 120) return;
    low[i] = 0; wwhd_log_int("rime: a ChuChu of R3 was afloat in the trench, back to its place: chu", i + 1); wwhd_log_int("  x", (s32)pos[0]); wwhd_log_int("  y", (s32)pos[1]); wwhd_log_int("  z", (s32)pos[2]);
    pos[0] = old[0] = home[0]; pos[1] = old[1] = home[1]; pos[2] = old[2] = home[2]; speed[0] = speed[1] = speed[2] = 0; *(volatile f32*)(a + 0x370) = 0;
}

/* ---- saves from before this room ----
 * The port numbers chests and the doors' own switches by their order in the stage: a save from 0.10.2e or older, with progress in the
 * dungeon, would be read wrong. Switch layout-2 (63) is set at the first visit; progress without it is such a save: a warning (nothing is
 * changed in it). A new visit meets a crystal or area switch in R1 before any of these can be on. */
#define SW_LAYOUT 63
static f32 warn_t; static u32 layout_seen;
static const char warn1[] = "This save is from an older version of the Rime Observatory.";
static const char warn2[] = "Its rooms have changed: doors and chests may be wrong. Please start the dungeon anew.";
static wwhd_hud_element warn_e;
static void warn_hud(u32 list) {
    if (warn_t <= 0) return;
    warn_e = (wwhd_hud_element){.kind = WWHD_HUD_RECT, .anchor = WWHD_HUD_TOP_LEFT, .x = 190, .y = 250, .w = 900, .h = 110, .thickness = 1, .u1 = 1, .v1 = 1, .rgba = 0x0A1428D8u};
    wwhd_hud_emit(list, &warn_e);
    warn_e.kind = WWHD_HUD_TEXT; warn_e.x = 222; warn_e.y = 268; warn_e.size = 30; warn_e.rgba = 0xF0D27AFFu; warn_e.text = warn1; warn_e.text_bytes = sizeof warn1 - 1; wwhd_hud_emit(list, &warn_e);
    warn_e.y = 314; warn_e.size = 22; warn_e.rgba = 0xE8F6FFFFu; warn_e.text = warn2; warn_e.text_bytes = sizeof warn2 - 1; wwhd_hud_emit(list, &warn_e);
}
static void layout_check(void) {
    static const u8 progress[] = {1, 4, 8, 18, 19, 20, 38, 42, 43, 61, 62};
    u32 i;
    if (warn_t > 0) warn_t -= 1.0f / 30.0f;
    if (!rime_in_dungeon()) { if (layout_seen && ++layout_seen > 300) layout_seen = 0; return; }   /* a room without such switches, or out of the dungeon */
    if (layout_seen) { layout_seen = 1; return; }
    layout_seen = 1;
    if (sw_on(SW_LAYOUT)) return;
    /* layout-2 off with progress: the sky island's switch bug (try 5) turned it off in every dungeon visit, so such a save is far more
     * likely that than a save from 0.10.2e or older: layout-2 is set again, without the warning */
    for (i = 0; i < sizeof progress; i++) if (sw_on(progress[i])) { wwhd_log("rime: progress without layout-2 (the sky island's switch bug turned it off): layout-2 on again"); break; }
    sw_set(SW_LAYOUT, 1);
}

/* called from mod.c's Link step: register once (only the dungeon package declares the actors) */
void lampwarden_step(void) {
    if (!pad_on) { pad_on = 1; if (!wwhd_input_filter_register(pad)) wwhd_log("lampwarden: no input filter"); }
    if (!hud_on) { hud_on = wwhd_hud_register(hud, WWHD_HUD_TV) != 0; if (hud_on) wwhd_log("lampwarden: name card ready"); }
    layout_check(); gift_step(); flinch_step(); cam_watch(); atmosphere(); fx_flush();
    if (registered) return;
    if (wwhd_actor_register("lampwarden", &warden_b)) {
        registered = 1;
        wwhd_actor_register("lw_mist", &mist_b); wwhd_actor_register("lw_marks", &marks_b);
        wwhd_actor_register("lw_wisp1", &wisp_b); wwhd_actor_register("lw_wisp2", &wisp_b); wwhd_actor_register("lw_wisp3", &wisp_b);
        wwhd_actor_register("lw_glow", &mist_b); wwhd_actor_register("lw_beacon", &mist_b);
        wwhd_log("lampwarden: registered");
    }
}
