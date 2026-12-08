/* SPDX-License-Identifier: MPL-2.0
 * The island's doors (lab version). The Rime Observatory's package stays as it is: its Frost Gate leads to the sea (square 13) and so does the
 * light behind Ophion. While Link is in its stage, this code turns both ways onto the island; the island's own door (an exit to square 13,
 * point 250) becomes the way into the Frost Gate. NAMES come from the port's hash of package and stage ids (names.h, made by lab/two.py). */
#include "wwhd_guest.h"
#include "wwhd/functions.h"
#include "wwhd/data.h"
#include "wwhd/bindings.h"
#include "names.h"
#include "isle_music.c"
#include "story_code.c"
#include "skyfx.c"   /* the sky helper's: stars at night, the night drift, the evening light, warm lanterns, at most 90 flakes */   /* the story helper's start: Ho Ho's quest "hoho", then "wren" step 1 (story_step) */   /* the music helper's player (sky-island-4/music/pkg, copied): isle_music_init(), sky_music_area(n) */
WWHD_GAME_INFO_MEMBER(0x5134);
WWHD_GAME_INFO_MEMBER(0x5140);
static int same(u32 a, const char* s) { int i; for (i = 0; i < 8; i++) { char c = *(volatile char*)(a + i); if (c != s[i]) return 0; if (!c) return 1; } return 1; }
static void put(u32 a, const char* s, int room, int point) { int i, e = 0; for (i = 0; i < 8; i++) { if (!s[i]) e = 1; *(volatile char*)(a + i) = e ? 0 : s[i]; } *(volatile s16*)(a + 8) = (s16)point; *(volatile s8*)(a + 10) = (s8)room; *(volatile s8*)(a + 11) = -1; }
static int warm;
static void redirect(void) {
    u32 p = (u32)wwhd_play_get(), now, n; if (!p) return; now = p + WWHD_GAME_INFO_OFFSET(0x5134); n = p + WWHD_GAME_INFO_OFFSET(0x5140);
    { static int died; u32 gi = WWHD_GAME_DATA(0x101F84DC, u32); u16 life = gi ? *(volatile u16*)(gi + 0x22) : 1;
      if (life == 0 && same(now, DUNGEON)) died = 1; else if (died && life > 0 && !*(volatile u8*)(n + 12)) died = 0;      /* back in play after the Game Over */
      if (died) return; }   /* Link died in the dungeon: through the Game Over the game asks for the save's return place every frame (and refills life first); the port's return place takes him back into the dungeon (w5: 616 lines) */
    if (!*(volatile u8*)(n + 12) || !same(n, "sea") || *(volatile s8*)(n + 10) != 13) return;
    if (same(now, DUNGEON)) { static int evening; put(n, warm ? ISLE_WARM : ISLE, 0, warm ? 2 : 1); wwhd_log(warm ? "isle: out of the observatory onto the thawed island" : "isle: out of the observatory onto the island");
      if (warm && !evening) { evening = 1; wwhd_dKy_instant_timechg(18.f * 15.f); wwhd_log("isle: the thawed island first seen in golden evening (18:00)"); } }   /* the keep helper's kw3: at 21:00 the thaw reads colder than the frost; DESIGN.md "after Ophion: evening light" */
    else if (*(volatile s16*)(n + 8) == 250 && (same(now, ISLE) || same(now, ISLE_WARM))) { put(n, DUNGEON, 0, 0); wwhd_log("isle: into the Frost Gate"); }
}
/* A skipped scene doesn't run its end actions (the port), so a flight that is skipped would leave Link in the air over the sea, or over the clouds.
 * Whoever was carried (Link's procedure 169) and is free again without a change of stage and not at the landing goes to spawn 0: the landing, standing. */
WWHD_GAME_INFO_MEMBER(0x51D0);
static void flight(u32 l) {
    static int rode, rode_isle; u32 p = (u32)wwhd_play_get(), now, n; s32 proc = *(volatile s32*)(l + 0x65F0); f32 x = *(volatile f32*)(l + 0x314), y = *(volatile f32*)(l + 0x318), z = *(volatile f32*)(l + 0x31C); if (!p) return;
    now = p + WWHD_GAME_INFO_OFFSET(0x5134); n = p + WWHD_GAME_INFO_OFFSET(0x5140); if (!same(now, "sea") && !same(now, ISLE)) { rode = 0; return; }
    if (*(volatile u8*)(p + WWHD_GAME_INFO_OFFSET(0x51D0) + 0xC2)) { if (proc == 169 && y > (same(now, ISLE) ? 3000.f : CARRIED_Y)) { rode = 1; rode_isle = same(now, ISLE); } return; }   /* on the island only above 30 m: a Moblin's grab (procedure 169 too, the port helper's run pat4) lifts Link from the wall walk at 8 m by a few metres, Nine's flights pass 25 to 90 m */   /* an event runs; carried high (the story helper: a cutscene clip on the platform is procedure 169 too) */
    if (!rode) return; rode = 0; if (*(volatile u8*)(n + 12)) return;
    if (rode_isle != same(now, ISLE)) return;                                                                                 /* the ride ended in another stage (the ferry: island to platform or back): that stage's own scene landed him */                                                        /* the scene's own change of stage */
    if (same(now, ISLE) && y < LAND_Y + 60 && (x - LAND_X) * (x - LAND_X) + (z - LAND_Z) * (z - LAND_Z) < 600.f * 600.f) return;     /* landed */
    if (same(now, "sea") && y > 400.f && y < 800.f) { wwhd_log("isle: a ride ended with Link on the platform: nothing to do"); return; }   /* R11/n10h: the flight home and the reunion end on the platform (y 537); only a Link left in the air or the sea needs the landing */
    wwhd_dComIfGp_setNextStage((u32)ISLE, 0, 0, (u32)-1, 0, 0, 1, 0); wwhd_log("isle: the flight was skipped: Link goes to the landing");
}
/* A skipped arrival (the story helper's proposal): the only floors below -20 m in isle and isle-warm room 0 are the two cloud ledges (spawns 3 and 6),
 * where the arrivals start. Link standing there with no event for 3 s (the arrival's area trigger fires long before) goes to spawn 0, the landing. */
static void ledge_guard(u32 l) {
    static int n_; u32 p = (u32)wwhd_play_get(), now, n; int warm_ = 0; if (!p) return; now = p + WWHD_GAME_INFO_OFFSET(0x5134); n = p + WWHD_GAME_INFO_OFFSET(0x5140);
    if (same(now, ISLE_WARM)) warm_ = 1; else if (!same(now, ISLE)) { n_ = 0; return; }
    if (*(volatile u8*)(p + WWHD_GAME_INFO_OFFSET(0x51D0) + 0xC2) || *(volatile u8*)(n + 12) || *(volatile f32*)(l + 0x318) > -2000.f || *(volatile s8*)(l + 0x326) != 0) { n_ = 0; return; }
    if (++n_ < 90) return; n_ = 0;
    wwhd_dComIfGp_setNextStage((u32)(warm_ ? ISLE_WARM : ISLE), 0, 0, (u32)-1, 0, 0, 1, 0); wwhd_log("isle: Link stands on a cloud ledge with no scene (a skipped arrival): to the landing");
}
/* The take-off: while the flight's first demo still runs (the event holds the HUD hidden) and Link hangs on the bird high over the sea, the stage
 * changes with a fade, so no picture with hearts and buttons comes between the two scenes. The scene is broken off by it (its end actions don't run). */
static void lift_off(u32 l) {
    u32 p = (u32)wwhd_play_get(), n; if (!p || !same(p + WWHD_GAME_INFO_OFFSET(0x5134), "sea")) return; n = p + WWHD_GAME_INFO_OFFSET(0x5140);
    if (!*(volatile u8*)(p + WWHD_GAME_INFO_OFFSET(0x51D0) + 0xC2) || *(volatile s32*)(l + 0x65F0) != 169 || *(volatile f32*)(l + 0x318) < LIFT_Y || *(volatile u8*)(n + 12)) return;
    put(n, warm ? ISLE_WARM : ISLE, 0, story_ferry_point()); *(volatile u8*)(n + 13) = 0; *(volatile u8*)(n + 12) = 1; wwhd_log("isle: the bird is high enough: into the island's stage during the demo"); wwhd_dKy_instant_timechg(ARRIVE_HOUR * 15.f); wwhd_log("isle: the clock to the night on the way up (the user: dark by default)");   /* inside the scene's black; the clock runs on from there and a save keeps it */
}
WWHD_HOOK_RETURN(WWHD_ADDR_dComIfGp_setNextStage, isle_next, (u32 name)) { (void)name; redirect(); }
/* "Ophion beaten": the dungeon's switch 40 (his chest appears after his death scene; ROOMS-PREVIEW3.md). The save group's switches are in the
 * game's stage memory only while Link is in the dungeon's stage, which is where every way out onto the island starts. */
static int ophion_beaten(void) { u32 i = WWHD_GAME_DATA(0x101F84DC, u32); u32 p = (u32)wwhd_play_get(); return i && p && same(p + WWHD_GAME_INFO_OFFSET(0x5134), DUNGEON) && wwhd_dSv_info_c_isSwitch(i + 0x20, OPHION_SWITCH, 0) != 0; }
/* The gate (the design helper's own bars, 5 static mod actors gate-1..5 in isle room 0): when the island's switch "gate" (GATE_SWITCH) comes on they sink
 * GATE_SINK units over GATE_STEPS logic steps, and their collision goes; when the stage loads with the switch on they are down at once. */
static const f32 gate_x[5] = {-240, -120, 0, 120, 240};
static void bars_create(wwhd_actor_handle h, void* u, u32 r) { (void)h; (void)u; (void)r; }
static void bars_execute(wwhd_actor_handle h, void* u, f32 dt) { (void)h; (void)u; (void)dt; }
static const wwhd_actor_behavior_v1 bars_b = {32, 1, 0, bars_create, bars_execute, 0, 0, 0};   /* a handle for wwhd_actor_find needs a registered behaviour */
static void gate(void* link) {
    static int t = -1, down; static u32 seen; u32 p = (u32)wwhd_play_get(), i = WWHD_GAME_DATA(0x101F84DC, u32), h[5]; int k, on; f32 y;
    if (!p || !i || !same(p + WWHD_GAME_INFO_OFFSET(0x5134), ISLE)) { t = -1; down = 0; seen = 0; return; }
    for (k = 0; k < 5; k++) { static const char* id[5] = {"gate-1", "gate-2", "gate-3", "gate-4", "gate-5"}; h[k] = (u32)wwhd_actor_find(id[k]); if (!h[k]) return; }
    if (seen != h[0]) { seen = h[0]; on = wwhd_dSv_info_c_isSwitch(i + 0x20, GATE_SWITCH, 0) != 0; t = on ? GATE_STEPS : -1; down = 0; }   /* the actors are new: the room loaded */
    else if (t < 0 && wwhd_dSv_info_c_isSwitch(i + 0x20, GATE_SWITCH, 0)) { t = 0; wwhd_log("isle: the gate's switch is on: the bars sink"); wwhd_fopAcM_seStartCurrent(link, GATE_SOUND, 0); wwhd_quest_step("gate", 1, "The gate is open.", "The frozen island"); }   /* the story helper's hidden quest: its step 1 starts the scene "gate" (a still camera on the sinking bars, once) */   /* the game's gate sound (OBJ_MJ_GATE_OPEN), at Link: the gate is in view */
    if (t < 0 || down) return;
    if (t < GATE_STEPS) t++;
    y = GATE_SINK * (f32)t / GATE_STEPS; y = y * (f32)t / GATE_STEPS * (2.f - (f32)t / GATE_STEPS) / 1.f; if (t >= GATE_STEPS) y = GATE_SINK;      /* eased */
    for (k = 0; k < 5; k++) wwhd_actor_set_position((wwhd_actor_handle)h[k], gate_x[k], y + GATE_Y0, GATE_Z);
    if (t >= GATE_STEPS) { for (k = 0; k < 5; k++) wwhd_actor_set_collision((wwhd_actor_handle)h[k], 1.f, 1.f, 0); down = 1; wwhd_log("isle: the gate is down"); }
}
/* The Armos in two pairs, and the door locked on all four (coordinator's decisions after d1).
 * watcher-1/2 wake on the dial, watcher-3/4 on PAIR2_SWITCH. The code counts DEFEATED Armos: an Armos deleted while no change of stage is
 * pending (a stage change or a reload deletes them all with the next stage set; a scene only stops them, it deletes none). Two defeated:
 * PAIR2_SWITCH on. Four defeated: CLEAR_SWITCH on, the door's shutter switch, kept in the island's save group (it stays after saving and loading).
 * When the court loads, the count starts at 0; if the court is not clear and PAIR2_SWITCH is on (a save after a lost fight), it goes off again.
 * The coordinator (try 5), the game's way: a room cleared by defeating its enemies keeps its switch while you stay in the stage, so a lamp's catch
 * (the game's Search_Light_Find event reloads the island) keeps the beaten first pair: PAIR2_SWITCH stays on, the first pair's Armos are taken away
 * again as they reappear, and the count starts at 2. Only a Game Over or leaving the island starts the court over. */
static int am_dead, am_fresh = 1, am_keep;
static u32 isle_steps, isle_found_at;   /* sl_step's clock; the step a lamp last found Link (0: none since the last court load) */
static u32 am_last_play;
static void say_n(const char* w, int n) { char b[80]; int q = 0; while (*w && q < 70) b[q++] = *w++; b[q++] = ' '; b[q++] = '0' + n; b[q] = 0; wwhd_log(b); }
WWHD_HOOK(WWHD_ADDR_daAM2_Delete, isle_am_del, (void* ac)) {
    u32 p = (u32)wwhd_play_get(), i = WWHD_GAME_DATA(0x101F84DC, u32), n, a = (u32)ac;
    if (!p || !i || !same(p + WWHD_GAME_INFO_OFFSET(0x5134), ISLE)) return;
    n = p + WWHD_GAME_INFO_OFFSET(0x5140); if (*(volatile u8*)(n + 12)) return;               /* the stage is being left or reloaded: not a defeat */
    /* the game's way (the limits helper: a room unloaded by the game or a live room swap deleted all four and "beat" the court): d_a_am2's
     * own death sets health <= 0 before it deletes itself (and marks itself beaten in the save); a fall out of its home room, a room's unload
     * and our own taking away of the first pair after a catch delete it alive. Its room deleting (dStage_roomStatus_c mFlags bit 4,
     * mStatus at 0x1047E8E8, 0x22C a room, mFlags at 0x21C) is never a defeat either. */
    { s8 room = *(volatile s8*)(a + 0x2FE), hp = *(volatile s8*)(a + 0x3A1);                    /* fopAc_ac_c home.roomNo, health */
      if (room >= 0 && room < 64 && ((&WWHD_GAME_DATA(0x1047E8E8, u8))[room * 0x22C + 0x21C] & 4)) return;
      if (hp > 0) return; }
    am_dead++; say_n("isle: an Armos is defeated, defeated so far", am_dead);
    if (am_dead >= 2 && !wwhd_dSv_info_c_isSwitch(i + 0x20, PAIR2_SWITCH, 0)) { wwhd_dSv_info_c_onSwitch(i + 0x20, PAIR2_SWITCH, 0); wwhd_log("isle: the first pair of Armos is beaten: the second pair wakes"); }
    if (am_dead >= 4 && !wwhd_dSv_info_c_isSwitch(i + 0x20, CLEAR_SWITCH, 0)) { wwhd_dSv_info_c_onSwitch(i + 0x20, CLEAR_SWITCH, 0); wwhd_log("isle: all four Armos are beaten: the door's bars open"); }
}
/* The Armos as they run (positions and whether they have moved from where they stood): for the log, and for the guard below. */
#define NAM 8
static u32 am_a[NAM], am_seen[NAM], am_tick; static f32 am_x0[NAM], am_z0[NAM]; static int am_moved[NAM], am_gone[NAM];
WWHD_HOOK(WWHD_ADDR_daAM2_Execute, isle_am_run, (void* ac)) {
    u32 a = (u32)ac; int k, f = -1; f32 x = *(volatile f32*)(a + 0x314), z = *(volatile f32*)(a + 0x31C);
    for (k = 0; k < NAM; k++) if (am_a[k] == a) f = k;
    for (k = 0; k < NAM && f < 0; k++) if (!am_a[k] || am_tick > am_seen[k] + 30) { f = k; am_a[k] = a; am_x0[k] = x; am_z0[k] = z; am_moved[k] = 0; am_gone[k] = 0; }
    if (f < 0) return; am_seen[f] = am_tick;
    if (am_keep && !am_gone[f] && (am_z0[f] + 1200.f) * (am_z0[f] + 1200.f) < 200.f * 200.f && (am_x0[f] * am_x0[f] - 640000.f) * (am_x0[f] * am_x0[f] - 640000.f) < 1e11f) {   /* watcher-1/2 (x -800 / 800, z -1200) */
        am_gone[f] = 1; wwhd_fopAcM_delete_actor(a); wwhd_log("isle: a first-pair Armos stays beaten (after a catch)"); if (++am_keep > 2) am_keep = 0; return; }
    if (!am_moved[f] && (x - am_x0[f]) * (x - am_x0[f]) + (z - am_z0[f]) * (z - am_z0[f]) > 900.f) am_moved[f] = 1;
}
static void say_i(const char* w, int a, int b, int c) { char t[120]; int q = 0, v, d, i; int xs[3] = {a, b, c}; while (*w && q < 80) t[q++] = *w++;
    for (i = 0; i < 3; i++) { v = xs[i]; t[q++] = ' '; if (v < 0) { t[q++] = '-'; v = -v; } for (d = 100000; d > 1 && v < d; d /= 10) ; for (; d; d /= 10) t[q++] = '0' + (v / d) % 10; } t[q] = 0; wwhd_log(t); }
static void pairs(void) {
    u32 p = (u32)wwhd_play_get(), i = WWHD_GAME_DATA(0x101F84DC, u32);
    if (!p || !i || !same(p + WWHD_GAME_INFO_OFFSET(0x5134), ISLE)) { am_fresh = 1; return; }
    if (*(volatile u8*)(p + WWHD_GAME_INFO_OFFSET(0x5140) + 12)) { am_fresh = 1; return; }   /* leaving or reloading (a Game Over): the Armos come back */
    if (am_fresh || p != am_last_play) { int caught = isle_found_at && isle_steps - isle_found_at < 900; am_fresh = 0; am_last_play = p; am_dead = 0; am_keep = 0; isle_found_at = 0; { int q_; for (q_ = 0; q_ < NAM; q_++) { am_a[q_] = 0; am_gone[q_] = 0; } }   /* a reload may give the new Armos the old ones' addresses: forget the old table */ say_i("isle: court code (" DESIGN_NAME "): switches dial, pair-2, court-clear", DIAL_SWITCH, PAIR2_SWITCH, CLEAR_SWITCH);
        if (caught && !wwhd_dSv_info_c_isSwitch(i + 0x20, CLEAR_SWITCH, 0) && wwhd_dSv_info_c_isSwitch(i + 0x20, PAIR2_SWITCH, 0)) { am_dead = 2; am_keep = 1; wwhd_log("isle: back after a lamp's catch: the court keeps its beaten first pair (pair-2 stays on)"); }
        else if (!wwhd_dSv_info_c_isSwitch(i + 0x20, CLEAR_SWITCH, 0) && wwhd_dSv_info_c_isSwitch(i + 0x20, PAIR2_SWITCH, 0)) { wwhd_dSv_info_c_offSwitch(i + 0x20, PAIR2_SWITCH, 0); wwhd_log("isle: the court is not clear: the second pair sleeps again"); } }
    am_tick++;
    { static u32 stuck; int k, alive = 0, sleeping = 0; for (k = 0; k < NAM; k++) if (am_a[k] && am_tick <= am_seen[k] + 3) { alive++; if (!am_moved[k]) sleeping++; }
      if (am_tick % 1800 == 0 && alive && am_dead < 4 && wwhd_dSv_info_c_isSwitch(i + 0x20, DIAL_SWITCH, 0)) for (k = 0; k < NAM; k++) if (am_a[k] && am_tick <= am_seen[k] + 3) say_i(am_moved[k] ? "isle: Armos awake at x z, defeated so far" : "isle: Armos asleep at x z, defeated so far", (int)*(volatile f32*)(am_a[k] + 0x314), (int)*(volatile f32*)(am_a[k] + 0x31C), am_dead);
      /* the guard (no softlock): the first pair beaten, pair-2 on, and the rest still asleep for 20 s: pair-2 off and on again, so they get their switch once more */
      if (am_dead >= 2 && am_dead < 4 && sleeping == alive && alive && wwhd_dSv_info_c_isSwitch(i + 0x20, PAIR2_SWITCH, 0)) { if (++stuck == 600) { stuck = 0; wwhd_dSv_info_c_offSwitch(i + 0x20, PAIR2_SWITCH, 0); wwhd_dSv_info_c_onSwitch(i + 0x20, PAIR2_SWITCH, 0); wwhd_log("isle: the second pair still sleeps after 20 s: their switch once more"); } } else stuck = 0; }
}
/* Day and night enemies (the user): both sets stand in the stage table; the set that doesn't fit the save's clock (night 16:00-4:00, as the lamps)
 * is deleted: at once when it appears (the stage's load), or later when the hour passes only while it is more than 30 m from Link (never in view).
 * A set that should come back appears at the next load of the island (the kit can't make stage enemies later). Actors are known by where they first stood. */
#define NSET 40
static const f32 day_xz[][2] = DAY_SET, night_xz[][2] = NIGHT_SET;
static u32 st_a[NSET], st_seen[NSET], st_tick; static int st_kind[NSET];      /* 1 day set, 2 night set, 0 neither */
static f32 isle_lx, isle_lz; static int isle_on;
static int night_now(void) { u32 gi = WWHD_GAME_DATA(0x101F84DC, u32); f32 t = gi ? *(volatile f32*)(gi + 0x44) : 165.f; return t >= 240.f || t <= 60.f; }
static void set_check(u32 a) {
    int k, f = -1, fresh = 0, j; f32 x = *(volatile f32*)(a + 0x314), z = *(volatile f32*)(a + 0x31C), d;
    if (!isle_on || (DAY_N == 0 && NIGHT_N == 0)) return;
    for (k = 0; k < NSET; k++) if (st_a[k] == a) f = k;
    for (k = 0; k < NSET && f < 0; k++) if (!st_a[k] || st_tick > st_seen[k] + 30) { f = k; st_a[k] = a; st_kind[k] = 0; fresh = 1;
        { f32 best = 200.f * 200.f;   /* the nearest table place within 2 m */
          for (j = 0; j < DAY_N; j++) { d = (x - day_xz[j][0]) * (x - day_xz[j][0]) + (z - day_xz[j][1]) * (z - day_xz[j][1]); if (d < best) { best = d; st_kind[k] = 1; } }
          for (j = 0; j < NIGHT_N; j++) { d = (x - night_xz[j][0]) * (x - night_xz[j][0]) + (z - night_xz[j][1]) * (z - night_xz[j][1]); if (d < best) { best = d; st_kind[k] = 2; } } } }
    if (f < 0) return; st_seen[f] = st_tick;
#if PATROL_LOG
    { static u32 load_t, last_tick; if (st_tick > last_tick + 30) load_t = st_tick; last_tick = st_tick;   /* a lab build only: each guard's place every 2 s for its first 60 s on the stage */
      if (st_kind[f] > 0 && st_tick - load_t < 1800 && (st_tick - load_t) % 60 == 0) say_i(st_kind[f] == 1 ? "isle: patrol day guard x z, slot" : "isle: patrol night guard x z, slot", (int)x, (int)z, f); }
#endif
    if (st_kind[f] <= 0 || (st_kind[f] == 2) == night_now()) return;   /* -1: already deleted (it may still run a step or two) */
    d = (x - isle_lx) * (x - isle_lx) + (z - isle_lz) * (z - isle_lz);
    if (fresh || d > 3000.f * 3000.f) { wwhd_fopAcM_delete_actor(a); wwhd_log(st_kind[f] == 1 ? "isle: a day guard goes (night)" : "isle: a night guard goes (day)"); st_kind[f] = -1; }
}
WWHD_HOOK(WWHD_ADDR_daBk_Execute, isle_bk, (void* ac)) { set_check((u32)ac); }
WWHD_HOOK(WWHD_ADDR_daKi_Execute, isle_ki, (void* ac)) { set_check((u32)ac); }
/* Island B's searchlights (the user: our own, with the game's look and rules, and the game's hours). Each lamp: the skinned beacon "lamp-N-lit" on its
 * tower deck and its spot "sl-beam-N" (the disc). Night (the save's clock, 16:00-4:00, as d_a_obj_search reads it): the beacon's "frost" and "band"
 * glow and warm up over 1 s, the spot sweeps its path at 20 units a step. Day: glow 0, cold colours, the spot parked out of sight, no catch.
 * Caught: inside the spot (radius 4.6 m, the FF catch capsule) and within 2.5 m of its height for 15 steps (0.5 s), moving (standing still hides him), more than
 * 20 m from the lens, and nothing between the lens and him (the game's line check against the stage's collision, as the game's searchlight does).
 * Then a short "found" moment (a sound, Link held for 1 s) and back to the lamp's point (7, 8, 9). */
/* the bots' and spot checks' test aids, off in the package (option test_aids, the coordinator: no test aid that writes game switches
 * runs in the published mod): reading the port's lamps for the spot log and the found log, and switches 62/63 (a lit spot near / close) */
static int isle_test_aids(void) { static int on = -1; if (on < 0) on = wwhd_config_bool("test_aids", 0) ? 1 : 0; return on; }
static u32 sl_near_t = 0xFFFF0000u, sl_close_t = 0xFFFF0000u;   /* sl_close_t: a lit spot within 7.5 m of Link, coming or going (switch 62: the bots back off into cover) */   /* test aid: the step a lit spot was last within 10 m of Link (switch 63 for the bots) */
static wwhd_actor_state_v1 g_st;
static u32 ev_calm;   /* steps since a scene last ran (isle_step); the beam cones come back only after 90 (3 s): n40b, the cone came back in the demo's last shot */   /* wwhd_actor_get writes only into the mod's own memory (p7 actor_buffer): a stack buffer is refused (e16n: bars at 0 0) */
#if SL_N > 0 && !PORT_SL   /* PORT_SL: the port's data searchlight runs the lamps (sweep, head, light, beam, catch); none of this */
static const f32 sl_lens[SL_N][3] = SL_LENS, sl_path[SL_N][8][3] = SL_PATH, sl_r[SL_N] = SL_R; static const int sl_np[SL_N] = SL_NP;
static f32 sl_sp[SL_N][3], sl_fade; static int sl_seg[SL_N], sl_dir[SL_N], sl_cnt[SL_N], sl_init, sl_done, sl_hold, sl_catch_k; static f32 sl_px, sl_pz; static int sl_game_catch;   /* SEARCH_FIND: the game's event put Link back; the island's hold only re-arms the lamps (30 s) */
WWHD_GAME_INFO_MEMBER(0x12A0);
static u8 sl_lc[0x70] __attribute__((aligned(16)));
static int sl_wall_keep(const f32* a, const f32* b) {   /* the game's own line check (d_a_obj_search's recipe): 1 when the stage's collision is between a and b */
    u32 q = (u32)sl_lc, p = (u32)wwhd_play_get(); int hit;
    if (!p) return 0;
    wwhd_cBgS_LinChk_ctor((void*)q);
    *(volatile u32*)(q + 0x00) = q + 0x58; *(volatile u32*)(q + 0x04) = q + 0x64; *(volatile u32*)(q + 0x10) = 0x1002EF34; *(volatile u32*)(q + 0x20) = 0x1002EF44;
    *(volatile u32*)(q + 0x58) = 0x1002EF64; *(volatile u8*)(q + 0x5C) = 0; *(volatile u8*)(q + 0x5D) = 1; *(volatile u8*)(q + 0x5E) = 0; *(volatile u8*)(q + 0x5F) = 0;
    *(volatile u8*)(q + 0x60) = 0; *(volatile u8*)(q + 0x61) = 0; *(volatile u8*)(q + 0x62) = 0; *(volatile u32*)(q + 0x64) = 0x1002EF54; *(volatile u32*)(q + 0x68) = 3;
    wwhd_dBgS_LinChk_Set(q, (u32)a, (u32)b, 0);
    hit = wwhd_line_cross_02008860((void*)(p + WWHD_GAME_INFO_OFFSET(0x12A0)), (void*)q) != 0;
    *(volatile u32*)(q + 0x58) = 0x1002EEE4; *(volatile u32*)(q + 0x64) = 0x1002EEA4; *(volatile u32*)(q + 0x20) = 0x1002EE94;
    return hit;   /* the caller reads the cross point, then sl_lc_done() */
}
static void sl_lc_done(void) { wwhd_cBgS_Chk_delete_02008B4C((void*)sl_lc, 0); }
static __attribute__((unused)) int sl_wall(const f32* a, const f32* b) { int h = sl_wall_keep(a, b); sl_lc_done(); return h; }
static f32 sqrt_f(f32 d) { f32 q = d > 1 ? d : 1; int k; if (d <= 0) return 0; for (k = 0; k < 16; k++) q = .5f * (q + d / q); return q; }
static void sl_filter(wwhd_input_state* st) { if (sl_hold > 0) { st->buttons = 0; st->lx = st->ly = st->rx = st->ry = 0; } }
static void sl_noop_c(wwhd_actor_handle h, void* u, u32 r) { (void)h; (void)u; (void)r; }
static void sl_noop_e(wwhd_actor_handle h, void* u, f32 dt) { (void)h; (void)u; (void)dt; }
static const wwhd_actor_behavior_v1 sl_b = {32, 1, 0, sl_noop_c, sl_noop_e, 0, 0, 0};
/* the two beam cones: parked (30000 units down) by their own execute while a scene runs, as Link's step (sl_step) may not run then (a85n: the arrival
 * flew past a cone still at its manifest place); they start parked in the manifest too, and sl_step puts them back once play resumes */
static void cone_e(wwhd_actor_handle h, void* u, f32 dt) { u32 p = (u32)wwhd_play_get(); wwhd_actor_state_v1* sp_ = &g_st; (void)u; (void)dt;
    if (!p || ev_calm >= 90) return;
    sp_->size = sizeof g_st; sp_->version = 1; if (wwhd_actor_get(h, sp_) && sp_->position.y > -20000.f) wwhd_actor_set_position(h, sp_->position.x, sp_->position.y - 30000.f, sp_->position.z); }
static const wwhd_actor_behavior_v1 cone_b = {32, 1, 0, sl_noop_c, cone_e, 0, 0, 0};
static const char* const sl_ids[3][2] = {{"lamp-1-lit", "sl-beam-1"}, {"lamp-2-lit", "sl-beam-2"}, {"lamp-3-lit", "sl-beam-3"}};
static const char* const sl_cone_ids[3] = {"sl-cone-1", "sl-cone-2", "sl-cone-3"};
static const char* const sl_lcone_ids[3] = {"sl-lcone-1", "sl-lcone-2", "sl-lcone-3"};   /* the lens part of the beam: a unit cone, scaled per lamp in the manifest, aimed at the spot */   /* the light cone (skinned, apex at the lens, +z ahead, bone "tip" carries the end ring) */
static f32 at2(f32 y, f32 x) { f32 ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, t, a; if (ax + ay < 1e-6f) return 0; t = ax > ay ? ay / ax : ax / ay; a = t * (.9998660f + t * t * (-.3302995f + t * t * (.1801410f + t * t * (-.0851330f + t * t * .0208351f)))); if (ay > ax) a = 1.5707963f - a; if (x < 0) a = 3.1415927f - a; return y < 0 ? -a : a; }   /* k93: the port keeps the id's pointer, so the ids must live for good (a stack buffer made them garbage) */
static void sl_register(void) { int k; for (k = 0; k < SL_N && k < 3; k++) { wwhd_actor_register(sl_ids[k][0], &sl_b); wwhd_actor_register(sl_ids[k][1], &sl_b); wwhd_actor_register(sl_cone_ids[k], &cone_b); wwhd_actor_register(sl_lcone_ids[k], &cone_b); } wwhd_input_filter_register(sl_filter); }
static wwhd_actor_handle sl_find(const char* base, int pos, int k) { char id[16]; int j; for (j = 0; base[j]; j++) id[j] = base[j]; id[j] = 0; id[pos] = '1' + k; return wwhd_actor_find(id); }
static const f32 sl_tw[SL_N][3] = SL_TOWER;   /* each lamp's tower (the design helper): centre x, z and drum radius, game units */
static f32 sl_st[3][3];                          /* where the beam leaves its tower this step */
static void sl_start(int k) {   /* the lens-to-spot line's exit from the tower's cylinder (radius + 0.5 m) in x/z; the lens itself if it is outside */
    f32 Lx = sl_lens[k][0], Ly = sl_lens[k][1], Lz = sl_lens[k][2], Dx = sl_sp[k][0] - Lx, Dy = sl_sp[k][1] - Ly, Dz = sl_sp[k][2] - Lz, R = sl_tw[k][2] + 50.f,
        ox = Lx - sl_tw[k][0], oz = Lz - sl_tw[k][1], a = Dx * Dx + Dz * Dz, b = 2.f * (ox * Dx + oz * Dz), c = ox * ox + oz * oz - R * R, u = 0.f;
    if (c < 0.f && a > 1.f) { f32 q = b * b - 4.f * a * c; u = (-b + sqrt_f(q > 0.f ? q : 0.f)) / (2.f * a); if (u < 0.f) u = 0.f; if (u > .9f) u = .9f; }
    sl_st[k][0] = Lx + Dx * u; sl_st[k][1] = Ly + Dy * u; sl_st[k][2] = Lz + Dz * u; }
static f32 sl_tg[SL_N][3];                           /* the sweep's aim target on the path (the game: dLib_pathMove's point); the spot is where the head's ray hits */
static s16 sl_yaw[3], sl_pitch[3]; static u32 sl_bn[3][2]; static wwhd_bone_pose sl_pose[2];   /* the head's angles (s16, like the game's), the yoke and head bones */
static f32 sin_s(s16 a) { f32 x = (f32)a * (3.14159265f / 32768.f), x2 = x * x; if (x > 1.5707963f) { x = 3.14159265f - x; x2 = x * x; } else if (x < -1.5707963f) { x = -3.14159265f - x; x2 = x * x; }
    return x * (1.f - x2 / 6.f * (1.f - x2 / 20.f * (1.f - x2 / 42.f * (1.f - x2 / 72.f)))); }
static f32 cos_s(s16 a) { return sin_s((s16)(a + 0x4000)); }
static s16 calc_s(s16 cur, s16 want, int div, int mx) { s32 d = (s16)(want - cur), st = d / div; if (st > mx) st = mx; if (st < -mx) st = -mx; if (!st && d) st = d > 0 ? 1 : -1; return (s16)(cur + st); }   /* the game's cLib_addCalcAngleS2 */
static int sl_ray(const f32* a, const f32* b, f32* hit) {   /* sl_wall with the cross point: cBgS_LinChk's mLin end (+0x30) after LineCross, the game's GetCross */
    u32 q = (u32)sl_lc; int h = sl_wall_keep(a, b); if (h) { hit[0] = *(volatile f32*)(q + 0x30); hit[1] = *(volatile f32*)(q + 0x34); hit[2] = *(volatile f32*)(q + 0x38); } else { hit[0] = b[0]; hit[1] = b[1]; hit[2] = b[2]; } sl_lc_done(); return h; }
static void sl_step(u32 l) {
#if SL_GAME
    { u32 p = (u32)wwhd_play_get(); int k; f32 f; if (!p || !same(p + WWHD_GAME_INFO_OFFSET(0x5134), ISLE)) return;   /* the game's searchlight does beam, spot and catch (p7 1799487f1); only the lamp heads' night glow stays mine */
      sl_fade += night_now() ? 1.f / 30 : -1.f / 30; if (sl_fade < 0) sl_fade = 0; if (sl_fade > 1) sl_fade = 1; f = sl_fade;
      for (k = 0; k < SL_N; k++) { wwhd_actor_handle hl = wwhd_actor_find(sl_ids[k][0]); if (hl) { wwhd_actor_material_glow(hl, "frost", 1.4f * f); wwhd_actor_material_glow(hl, "band", 2.0f * f);
          wwhd_actor_material_color(hl, "frost", .85f + .75f * f, .92f + .33f * f, 1.f - .3f * f); wwhd_actor_material_color(hl, "band", .7f + .3f * f, .75f + .25f * f, .85f + .15f * f); } }
      (void)l; return; }
#endif
    u32 p = (u32)wwhd_play_get(), n; f32 lx, ly, lz, mv, f; int k, night;
    if (!p || !same(p + WWHD_GAME_INFO_OFFSET(0x5134), ISLE)) { sl_init = 0; sl_done = 0; sl_hold = 0; return; }
    night = night_now(); lx = *(volatile f32*)(l + 0x314); ly = *(volatile f32*)(l + 0x318); lz = *(volatile f32*)(l + 0x31C);
    mv = (lx - sl_px) * (lx - sl_px) + (lz - sl_pz) * (lz - sl_pz); sl_px = lx; sl_pz = lz;
    if (!sl_init) { for (k = 0; k < SL_N; k++) { sl_sp[k][0] = sl_tg[k][0] = sl_path[k][0][0]; sl_sp[k][1] = sl_tg[k][1] = sl_path[k][0][1]; sl_sp[k][2] = sl_tg[k][2] = sl_path[k][0][2]; sl_seg[k] = 1 % sl_np[k]; sl_dir[k] = 1; sl_cnt[k] = 0; } sl_fade = night ? 1.f : 0.f; sl_init = 1; }
    sl_fade += night ? 1.f / 30 : -1.f / 30; if (sl_fade < 0) sl_fade = 0; if (sl_fade > 1) sl_fade = 1; f = sl_fade;
    n = p + WWHD_GAME_INFO_OFFSET(0x5140);
    { static int rearm; if (sl_hold > 0 && --sl_hold == 0) { if (sl_game_catch) { sl_game_catch = 0; rearm = 150; }   /* the game's event moves Link; the lamps re-arm 150 steps after it ends (below) */ else { put(n, ISLE, 0, CATCH_POINT >= 0 ? CATCH_POINT : 7 + sl_catch_k);   /* e33n: the lamps' posts (7..9) lie in their own sweeps, so a re-armed lamp caught Link again at once; like the fortress's jail, a catch sends him out of the lamps' reach: the landing (point 0) */ *(volatile u8*)(n + 13) = 0; *(volatile u8*)(n + 12) = 1; wwhd_log("isle: back to the lamp's point"); rearm = 150; } }
      else if (sl_done && rearm > 0 && !*(volatile u8*)(n + 12) && !*(volatile u8*)(p + WWHD_GAME_INFO_OFFSET(0x51D0) + 0xC2) && --rearm == 0) { int j; sl_done = 0; for (j = 0; j < SL_N; j++) sl_cnt[j] = 0; wwhd_log("isle: the lamps watch again"); } }   /* the user (try-3): every lamp catches again, 5 s after Link is back at a post (FF's searchlights catch every time) */
    for (k = 0; k < SL_N; k++) {
        wwhd_actor_handle hl = wwhd_actor_find(sl_ids[k][0]), hb = wwhd_actor_find(sl_ids[k][1]); f32 dx, dy, dz, d2, L, tx, ty, tz;
        { static const int off_sw[3] = SL_OFF_SW; u32 gq = WWHD_GAME_DATA(0x101F84DC, u32); static u8 told_off[3];   /* the user: each lamp is worked by a Bokoblin (d_a_obj_search's check_bk_control); its defeat switch puts the lamp out for good */
          if (k < 3 && off_sw[k] >= 0 && gq && wwhd_dSv_info_c_isSwitch(gq + 0x20, off_sw[k], 0)) {
            wwhd_actor_handle hc2 = wwhd_actor_find(sl_lcone_ids[k]);
            if (hl) { wwhd_actor_material_glow(hl, "frost", 0.f); wwhd_actor_material_glow(hl, "band", 0.f); wwhd_actor_material_color(hl, "frost", .85f, .92f, 1.f); wwhd_actor_material_color(hl, "band", .7f, .75f, .85f); }
            if (hb) wwhd_actor_set_position(hb, sl_lens[k][0], sl_lens[k][1] - 30000.f, sl_lens[k][2]); if (hc2) wwhd_actor_set_position(hc2, sl_lens[k][0], sl_lens[k][1] - 30000.f, sl_lens[k][2]);
            sl_cnt[k] = 0; if (!told_off[k]) { told_off[k] = 1; say_i("isle: a lamp is out for good (its operator is defeated): lamp, switch, -", k + 1, off_sw[k], 0); } continue; } }   /* no light spot, no catch: the loop goes on to the next lamp */
        if (hl) { wwhd_actor_material_glow(hl, "frost", 1.4f * f); wwhd_actor_material_glow(hl, "band", 2.0f * f);
                  wwhd_actor_material_color(hl, "frost", .85f + .75f * f, .92f + .33f * f, 1.f - .3f * f); wwhd_actor_material_color(hl, "band", .7f + .3f * f, .75f + .25f * f, .85f + .15f * f); }
        if (f <= 0.f) { wwhd_actor_handle hc = wwhd_actor_find(sl_cone_ids[k]); if (hb) wwhd_actor_set_position(hb, sl_sp[k][0], sl_sp[k][1] - 30000.f, sl_sp[k][2]); if (hc) wwhd_actor_set_position(hc, sl_sp[k][0], sl_sp[k][1] - 30000.f, sl_sp[k][2]); { wwhd_actor_handle hl2 = wwhd_actor_find(sl_lcone_ids[k]); if (hl2) wwhd_actor_set_position(hl2, sl_lens[k][0], sl_lens[k][1] - 30000.f, sl_lens[k][2]); } sl_cnt[k] = 0; continue; }
        tx = sl_path[k][sl_seg[k]][0]; ty = sl_path[k][sl_seg[k]][1]; tz = sl_path[k][sl_seg[k]][2]; dx = tx - sl_tg[k][0]; dy = ty - sl_tg[k][1]; dz = tz - sl_tg[k][2]; L = dx * dx + dy * dy + dz * dz;
        if (L <= 400.f) { sl_tg[k][0] = tx; sl_tg[k][1] = ty; sl_tg[k][2] = tz; if (sl_np[k] > 2) sl_seg[k] = (sl_seg[k] + 1) % sl_np[k]; else { if (sl_seg[k] + sl_dir[k] >= sl_np[k] || sl_seg[k] + sl_dir[k] < 0) sl_dir[k] = -sl_dir[k]; sl_seg[k] += sl_dir[k]; } }
        else { f32 q = 1.f; int it; for (it = 0; it < 12; it++) q = .5f * (q + L / q); sl_tg[k][0] += dx * 20.f / q; sl_tg[k][1] += dy * 20.f / q; sl_tg[k][2] += dz * 20.f / q; }
        {   /* the game's d_a_obj_search: the head turns to its target (the path point; Link + 1 m while it sees him) at cLib_addCalcAngleS2 rates (30 / 0x400 sweeping, 10 / 0x400 tracking);
             the beam starts at the lens front, runs along the head's +z, and stops at the first collision (light_matrix + wall_pos): that hit is the spot */
          f32 T[3], ddx, ddy, ddz, hh, ay = 0.f, dir[3], F[3], E[3]; s16 wy, wp, ayaw; int trk = sl_hold && sl_catch_k == k;   /* the game: the sweep goes on while it counts its 15 frames; the head locks on Link in FIND */
          if (trk) { T[0] = lx; T[1] = ly + 100.f; T[2] = lz; } else { T[0] = sl_tg[k][0]; T[1] = sl_tg[k][1]; T[2] = sl_tg[k][2]; }
          if (hl) { g_st.size = sizeof g_st; g_st.version = 1; if (wwhd_actor_get(hl, &g_st)) ay = g_st.rotation.y; }
          ayaw = (s16)(ay * (32768.f / 180.f)); ddx = T[0] - sl_lens[k][0]; ddy = T[1] - sl_lens[k][1]; ddz = T[2] - sl_lens[k][2]; hh = sqrt_f(ddx * ddx + ddz * ddz);
          wy = (s16)((s32)(at2(ddx, ddz) * (32768.f / 3.14159265f)) - ayaw); wp = (s16)(at2(-ddy, hh) * (32768.f / 3.14159265f));
          sl_yaw[k] = calc_s(sl_yaw[k], wy, trk ? 10 : 30, 0x400); sl_pitch[k] = calc_s(sl_pitch[k], wp, trk ? 10 : 30, 0x400);
          if (hl) { if (!sl_bn[k][0]) { sl_bn[k][0] = wwhd_actor_bone(hl, "yoke"); sl_bn[k][1] = wwhd_actor_bone(hl, "head"); say_i("isle: lamp head bones: lamp, yoke, head (0 = not found)", k + 1, (int)sl_bn[k][0], (int)sl_bn[k][1]); }
            if (sl_bn[k][0] && sl_bn[k][1]) { s16 hy = (s16)(sl_yaw[k] / 2), hp = (s16)(sl_pitch[k] / 2);
              sl_pose[0].bone = sl_bn[k][0]; sl_pose[0].flags = WWHD_BONE_ROTATE | WWHD_BONE_REPLACE; sl_pose[0].weight = 1.f; sl_pose[0].rotation[0] = 0.f; sl_pose[0].rotation[1] = sin_s(hy); sl_pose[0].rotation[2] = 0.f; sl_pose[0].rotation[3] = cos_s(hy);
              sl_pose[1].bone = sl_bn[k][1]; sl_pose[1].flags = WWHD_BONE_ROTATE | WWHD_BONE_REPLACE; sl_pose[1].weight = 1.f; sl_pose[1].rotation[0] = sin_s(hp); sl_pose[1].rotation[1] = 0.f; sl_pose[1].rotation[2] = 0.f; sl_pose[1].rotation[3] = cos_s(hp);
              { static u8 told_p[3]; if (!wwhd_actor_pose(hl, sl_pose, 2) && !told_p[k]) { told_p[k] = 1; wwhd_log("isle: the port refused a lamp head's pose"); } } } }
          wy = (s16)(ayaw + sl_yaw[k]); dir[0] = sin_s(wy) * cos_s(sl_pitch[k]); dir[1] = -sin_s(sl_pitch[k]); dir[2] = cos_s(wy) * cos_s(sl_pitch[k]);
          F[0] = sl_lens[k][0] + dir[0] * 100.f; F[1] = sl_lens[k][1] + dir[1] * 100.f; F[2] = sl_lens[k][2] + dir[2] * 100.f;   /* the lens front, head-local (0, 0, 1 m) */
          E[0] = F[0] + dir[0] * 16000.f; E[1] = F[1] + dir[1] * 16000.f; E[2] = F[2] + dir[2] * 16000.f;                      /* the game's beam: 160 m, cut at the first hit */
          { f32 G[3]; G[0] = sl_lens[k][0] + dir[0] * SL_SKIP; G[1] = sl_lens[k][1] + dir[1] * SL_SKIP; G[2] = sl_lens[k][2] + dir[2] * SL_SKIP; sl_ray(G, E, sl_sp[k]); }   /* catch1 (try-4): since the decks' parapets face in (lct4n), the beam from the lens front hit the lamp's own parapet ring and the spot sat on the deck; the line starts past the ring (SL_SKIP), as the fortress's lamps stand clear above their walls */ sl_st[k][0] = F[0]; sl_st[k][1] = F[1]; sl_st[k][2] = F[2]; }
#if LIGHT_SPOT
        { static u8 told[3]; if (hb) wwhd_actor_set_position(hb, sl_sp[k][0], sl_sp[k][1] - 30000.f, sl_sp[k][2]);   /* the flat disc goes: the ground is lit by the game's light */
          if (!wwhd_light_spot_strength(sl_st[k][0], sl_st[k][1], sl_st[k][2], sl_sp[k][0], sl_sp[k][1], sl_sp[k][2], sl_r[k], SPOT_STRENGTH, SPOT_RGB) && !told[k]) { told[k] = 1; wwhd_log("isle: the port refused a lamp's light spot"); } }   /* the coordinator: brighter and warmer; one call a lamp with a strength (p7 wwhd_light_spot_strength; 1 = the plain call) */
          /* HD's own directed light, as the Fortress searchlight lights the ground (decomp d_a_search _draw; HD hdRenderCommandMgr_c::enqueueExtra via p7 wwhd_light_spot) */
#else
        if (hb) wwhd_actor_set_position(hb, sl_sp[k][0], sl_sp[k][1] + 4.f, sl_sp[k][2]);
#endif
        { wwhd_actor_handle hc = wwhd_actor_find(sl_cone_ids[k]);   /* the light shaft (rigid, blended): standing on the spot, its +z turned up toward the lens */
          if (hc) { f32 dx_ = sl_lens[k][0] - sl_sp[k][0], dy_ = sl_lens[k][1] - sl_sp[k][1], dz_ = sl_lens[k][2] - sl_sp[k][2], hl = sqrt_f(dx_ * dx_ + dz_ * dz_);
            wwhd_actor_set_position(hc, sl_sp[k][0], sl_sp[k][1] + 4.f, sl_sp[k][2]);
            wwhd_actor_set_rotation(hc, -at2(dy_, hl) * 57.29578f * CONE_PITCH_SIGN, at2(dx_, dz_) * 57.29578f, 0); } }
        { wwhd_actor_handle hl2 = wwhd_actor_find(sl_lcone_ids[k]);   /* at the lens, +z aimed down at the spot */
          /* (sl_st is the lens front, set by the rig) */ (void)sl_start; /* the design helper (the user's shot 1): the beam starts where it leaves its tower, not inside the drum */
          if (hl2) { f32 dx_ = sl_sp[k][0] - sl_st[k][0], dy_ = sl_sp[k][1] - sl_st[k][1], dz_ = sl_sp[k][2] - sl_st[k][2], hl = sqrt_f(dx_ * dx_ + dz_ * dz_);
            wwhd_actor_set_position(hl2, sl_st[k][0], sl_st[k][1], sl_st[k][2]);
            wwhd_actor_set_rotation(hl2, -at2(dy_, hl) * 57.29578f * CONE_PITCH_SIGN, at2(dx_, dz_) * 57.29578f, 0);
            { f32 zs = sqrt_f(dx_ * dx_ + dy_ * dy_ + dz_ * dz_) / LCONE_LEN; static u8 told[3]; if (zs < .01f) zs = .01f; if (zs > 25.5f) zs = 25.5f;   /* option 1: stretched to the spot each step */
              if (!wwhd_actor_set_scale(hl2, 4.6f, 4.6f, zs) && !told[k]) { told[k] = 1; wwhd_log("isle: the port refused the lens cone's scale"); }
              { static u32 nocol[3]; if (nocol[k] != (u32)hl2) { nocol[k] = (u32)hl2; wwhd_actor_set_collision(hl2, 1.f, 1.f, 0); } } } } }   /* no cylinder (the port helper: flags 0, once per actor) */
        { u32 cb = (u32)wwhd_dCam_getBody(); f32 t = 1.f;   /* the camera near the beam (ls2n 8765/8815: a pale plane across the view): the beam narrows to nothing within 3 m of the camera */
          if (cb) { f32 ex = *(volatile f32*)(cb + 0x1C), ey = *(volatile f32*)(cb + 0x20), ez = *(volatile f32*)(cb + 0x24), ax = sl_st[k][0], ay = sl_st[k][1], az = sl_st[k][2],
                        bx = sl_sp[k][0] - ax, by = sl_sp[k][1] - ay, bz = sl_sp[k][2] - az, L2 = bx * bx + by * by + bz * bz, u = L2 > 1.f ? ((ex - ax) * bx + (ey - ay) * by + (ez - az) * bz) / L2 : 0.f, qx, qy, qz, d;
            if (u < 0.f) u = 0.f; if (u > 1.f) u = 1.f; qx = ax + bx * u - ex; qy = ay + by * u - ey; qz = az + bz * u - ez; d = sqrt_f(qx * qx + qy * qy + qz * qz);
            t = (d - (460.f * u + 200.f)) / 500.f; if (t < .01f) t = .01f; if (t > 1.f) t = 1.f; }   /* ls4n: the camera inside the cone: the cone's own radius there (0 at the lens, 4.6 m at the spot) plus 2 m */
          { wwhd_actor_handle hc = wwhd_actor_find(sl_cone_ids[k]), hl3 = wwhd_actor_find(sl_lcone_ids[k]); f32 dx3 = sl_sp[k][0] - sl_st[k][0], dy3 = sl_sp[k][1] - sl_st[k][1], dz3 = sl_sp[k][2] - sl_st[k][2], zs3 = sqrt_f(dx3 * dx3 + dy3 * dy3 + dz3 * dz3) / LCONE_LEN;
            if (zs3 < .01f) zs3 = .01f; if (zs3 > 25.5f) zs3 = 25.5f;
            if (hc) wwhd_actor_set_scale(hc, t, t, 1.f); if (hl3) wwhd_actor_set_scale(hl3, 4.6f * t, 4.6f * t, zs3); } }
        if (ev_calm < 90) {   /* a scene, or less than 3 s after one (the arrival, the talks): both cones parked, so none sweeps through the scene camera (the coordinator, n34b); the spot and the lamp's glow stay */
          wwhd_actor_handle hc = wwhd_actor_find(sl_cone_ids[k]), hl2 = wwhd_actor_find(sl_lcone_ids[k]);
          u32 r1 = hc ? wwhd_actor_set_position(hc, sl_sp[k][0], sl_sp[k][1] - 30000.f, sl_sp[k][2]) : 9, r2 = hl2 ? wwhd_actor_set_position(hl2, sl_lens[k][0], sl_lens[k][1] - 30000.f, sl_lens[k][2]) : 9;
          { static u32 pl; if (++pl % 120 == 1) { f32 y1 = 12345.f, y2 = 12345.f; g_st.size = sizeof g_st; g_st.version = 1;
              if (hc && wwhd_actor_get(hc, &g_st)) y1 = g_st.position.y; if (hl2 && wwhd_actor_get(hl2, &g_st)) y2 = g_st.position.y; say_i("isle: scene: cones parked? lamp, set shaft*10+lens, y shaft", k + 1, (int)(r1 * 10 + r2), (int)y1); say_i("isle: scene: lens cone y, scene flag, -", (int)y2, *(volatile u8*)(p + WWHD_GAME_INFO_OFFSET(0x51D0) + 0xC2), 0); } } }   /* diag (e15n: rays at the landing in the arrival) */
        { static u32 tick; if (k == 0) tick++; if (tick % 300 == 0) say_i(k == 0 ? "isle: lamp 1 spot x y z" : k == 1 ? "isle: lamp 2 spot x y z" : "isle: lamp 3 spot x y z", (int)sl_sp[k][0], (int)sl_sp[k][1], (int)sl_sp[k][2]);
          if (tick % 300 == 0 && k == 0) say_i("isle: lamps: Link x y z", (int)lx, (int)ly, (int)lz); if (tick % 300 == 0 && k == 0) say_i("isle: lamps: handles lit beam fade%", hl ? 1 : 0, hb ? 1 : 0, (int)(f * 100)); }
        { f32 ex0 = lx - sl_sp[k][0], ez0 = lz - sl_sp[k][2]; static f32 pd2[3] = {1e12f, 1e12f, 1e12f}; f32 d2n = ex0 * ex0 + ez0 * ez0; if (d2n < 1200.f * 1200.f && d2n < pd2[k] && f >= 1.f) sl_near_t = st_tick; if (d2n < 750.f * 750.f && f >= 1.f) sl_close_t = st_tick; pd2[k] = d2n; }   /* only while the spot comes closer (within 12 m): the bot holds back as it approaches and walks on behind it */   /* test aid: a lit spot within 10 m of Link (the bots read stage switch 63, a plain save-group switch: 0xF0 is a zone switch and asserted "zoneNo < ZONE_MAX", and wait, as a player times the sweep) */
        { f32 ex = lx - sl_sp[k][0], ez = lz - sl_sp[k][2]; static u32 nl; if (ex * ex + ez * ez < 1000.f * 1000.f && ++nl % 15 == 1) {   /* k98: why no catch? within 10 m of a spot, twice a second */
            say_i("isle: near a spot: lamp, dist cm, dy cm", k + 1, (int)sqrt_f(ex * ex + ez * ez), (int)(ly - sl_sp[k][1]));
            say_i("isle: near a spot: moving, fade%, event", (int)mv, (int)(f * 100), *(volatile u8*)(p + WWHD_GAME_INFO_OFFSET(0x51D0) + 0xC2));
            say_i("isle: near a spot: proc, next-stage, done/hold", *(volatile s32*)(l + 0x65F0), *(volatile u8*)(n + 12), sl_done * 10 + (sl_hold > 0)); } }
        if (f < 1.f || sl_done || sl_hold || *(volatile u8*)(p + WWHD_GAME_INFO_OFFSET(0x51D0) + 0xC2) || *(volatile s32*)(l + 0x65F0) == 169 || *(volatile u8*)(n + 12)) { sl_cnt[k] = 0; continue; }
        d2 = (lx - sl_lens[k][0]) * (lx - sl_lens[k][0]) + (ly - sl_lens[k][1]) * (ly - sl_lens[k][1]) + (lz - sl_lens[k][2]) * (lz - sl_lens[k][2]);
        { f32 ax = sl_st[k][0], ay2 = sl_st[k][1], az = sl_st[k][2], bx = sl_sp[k][0] - ax, by = sl_sp[k][1] - ay2, bz = sl_sp[k][2] - az, LL = bx * bx + by * by + bz * bz,
              cy = ly + 100.f, u = LL > 1.f ? ((lx - ax) * bx + (cy - ay2) * by + (lz - az) * bz) / LL : 0.f; if (u < 0.f) u = 0.f; if (u > 1.f) u = 1.f;
          dx = lx - (ax + bx * u); dy = cy - (ay2 + by * u); dz = lz - (az + bz * u); }   /* Link's distance to the beam's segment (the game's cM3dGCps, radius 460) */
        if (dx * dx + dy * dy + dz * dz < sl_r[k] * sl_r[k] && d2 > 2000.f * 2000.f) {   /* the game's player_check (wwhd_src d_a_obj_search): in the beam's 460 capsule and more than 2000 from the lamp; moving or not (only a still Link in a barrel is spared) */
            /* no line from Link to the lamp: the game's player_check (wwhd_src d_a_obj_search) is the capsule alone, and its beam is already cut at the first wall (ll3: a line from the chest to the lens front was blocked on the open court, so no lamp ever caught) */
            if (++sl_cnt[k] == 1) wwhd_log("isle: Link is in a lamp's spot");
            if (sl_cnt[k] >= 15) { sl_done = 1; sl_catch_k = k; sl_hold = 30; wwhd_fopAcM_seStartCurrent((void*)l, 0x834, 0);
#if SEARCH_FIND
              { wwhd_actor_handle hf = wwhd_actor_find(sl_ids[k][0]); if (hf && wwhd_search_find(hf, sl_lens[k][0], sl_lens[k][1], sl_lens[k][2], "stage:isle", 0, CATCH_POINT >= 0 ? CATCH_POINT : 7 + k)) { sl_game_catch = 1; wwhd_log("isle: the game's catch (Search_Light_Find) plays"); } }   /* the game's d_a_obj_search FIND: its event, cameras, Link facing the light, the reload at the point; the island's own put back stays as the fallback (0: logged by the port) */
#endif
              wwhd_log(k == 0 ? "isle: caught by lamp 1" : k == 1 ? "isle: caught by lamp 2" : "isle: caught by lamp 3"); }
        } else if (sl_cnt[k]) { if (mv <= 4.f) wwhd_log("isle: Link stands still in the spot: not seen"); sl_cnt[k] = 0; }
    }
}
#else
#if PORT_SL && SL_N > 0
static void psl_noop_c(wwhd_actor_handle h, void* u, u32 r) { (void)h; (void)u; (void)r; } static void psl_noop_e(wwhd_actor_handle h, void* u, f32 dt) { (void)h; (void)u; (void)dt; }
static const wwhd_actor_behavior_v1 psl_b = {32, 1, 0, psl_noop_c, psl_noop_e, 0, 0, 0};   /* dbg1: wwhd_actor_find gives a handle only to an actor with a registered behaviour ("zero until create dispatch"); a no-op one lets the island read the port lamps' state */
static void sl_register(void) { int k; if (!isle_test_aids()) return; for (k = 0; k < SL_N && k < 3; k++) wwhd_actor_register(k == 0 ? "lamp-1-lit" : k == 1 ? "lamp-2-lit" : "lamp-3-lit", &psl_b); }
#else
static void sl_register(void) {}
#endif
#if PORT_SL && SL_N > 0
/* the port's data searchlights (p12 #966): read each lamp's state for the bots' test aid (switches 62/63, as the island's own lamps did), the spot log (spotcheck) and the found/caught log */
static const char* const psl_ids[3] = {"lamp-1-lit", "lamp-2-lit", "lamp-3-lit"}; static wwhd_searchlight_v1 g_psl;
static void sl_step(u32 l) {
    static u32 tick; static u32 pmode[3]; static f32 pd2[3] = {1e12f, 1e12f, 1e12f}; int k; f32 lx = *(volatile f32*)(l + 0x314), lz = *(volatile f32*)(l + 0x31C); tick++; isle_steps++;
    for (k = 0; k < SL_N && k < 3; k++) {
        wwhd_actor_handle h = wwhd_actor_find(psl_ids[k]); f32 ex, ez, d2; g_psl.size = sizeof g_psl; g_psl.version = 1;
        { u32 ok_ = h ? wwhd_searchlight_state(h, &g_psl) : 0; static u32 dbg; if (dbg < 6 && (tick % 120 == 1)) { dbg++; say_i("isle: port lamp read: lamp, handle, ok", k + 1, (int)(h != 0), (int)ok_); }
          if (!ok_) { pd2[k] = 1e12f; continue; } }
        if (g_psl.mode == 2) isle_found_at = isle_steps ? isle_steps : 1;   /* the court keeps its progress through the catch that follows (pairs) */
        if (g_psl.mode == 2 && pmode[k] != 2) wwhd_log(k == 0 ? "isle: lamp 1 found Link (port)" : k == 1 ? "isle: lamp 2 found Link (port)" : "isle: lamp 3 found Link (port)");
        pmode[k] = g_psl.mode;
        if (tick % 300 == 0) { say_i(k == 0 ? "isle: lamp 1 spot x y z" : k == 1 ? "isle: lamp 2 spot x y z" : "isle: lamp 3 spot x y z", (int)g_psl.spot.x, (int)g_psl.spot.y, (int)g_psl.spot.z); say_i("isle: port lamp mode, light%, flags", (int)g_psl.mode, (int)(g_psl.light * 100), (int)g_psl.flags); }
        if (g_psl.mode == 0 || g_psl.light < 1.f) { pd2[k] = 1e12f; continue; }
        ex = lx - g_psl.spot.x; ez = lz - g_psl.spot.z; d2 = ex * ex + ez * ez;
        if (d2 < 1200.f * 1200.f && d2 < pd2[k]) sl_near_t = st_tick; if (d2 < 750.f * 750.f && d2 < pd2[k]) sl_close_t = st_tick; pd2[k] = d2; }   /* main (e38n p12: 33 catches): cover only from a spot coming toward Link, not one moving away */
}
#else
static void sl_step(u32 l) { (void)l; }
#endif
#endif
/* Void-out restarts (b2n: a fall replayed the arrival). Link enters the island at the cloud ledge (spawn 3 or 10), and the game's restart point is
 * where he started; a fall then sends him back there. Once he stands on one of the checkpoints (the landing, the court) out of any scene, the code
 * sets the game's restart there with the game's own setter (dSv_restart_c::setRoom, as Link's start and the doors do; the port helper). */
static const f32 rs_pts[][4] = RESTART_PTS;
static f32 rs_pos[3] __attribute__((aligned(8)));
static void restart_check(u32 l) {
    static int last = -1, cnt; u32 p = (u32)wwhd_play_get(), gi = WWHD_GAME_DATA(0x101F84DC, u32); int k; f32 x, y, z;
    if (!p || !gi || (!same(p + WWHD_GAME_INFO_OFFSET(0x5134), ISLE) && !same(p + WWHD_GAME_INFO_OFFSET(0x5134), ISLE_WARM))) { last = -1; return; }
    if (*(volatile u8*)(p + WWHD_GAME_INFO_OFFSET(0x51D0) + 0xC2) || *(volatile s8*)(l + 0x326) != 0) return;
    x = *(volatile f32*)(l + 0x314); y = *(volatile f32*)(l + 0x318); z = *(volatile f32*)(l + 0x31C);
    for (k = 0; k < RESTART_N; k++) if ((x - rs_pts[k][0]) * (x - rs_pts[k][0]) + (z - rs_pts[k][2]) * (z - rs_pts[k][2]) < 600.f * 600.f && y > rs_pts[k][1] - 200.f && y < rs_pts[k][1] + 300.f) break;
    if (k >= RESTART_N) { cnt = 0; return; }
    if (k == last || ++cnt < 30) return;   /* a second on it, once per checkpoint per load */
    last = k; cnt = 0; rs_pos[0] = rs_pts[k][0]; rs_pos[1] = rs_pts[k][1]; rs_pos[2] = rs_pts[k][2];
    wwhd_dSv_restart_c_setRoom_025B9810(gi + 0x1148, (u32)rs_pos, (u32)(s32)(rs_pts[k][3] * 65536.f / 360.f) & 0xFFFF, 0);
    wwhd_log(k == 0 ? "isle: a fall now restarts at the landing" : "isle: a fall now restarts at the court");
}
/* Island B's court bars (the design helper, e11n/e12n: the Armos went down the gate-lane stair): "court-bar-1".."court-bar-5" (gate_bars), placed
 * standing across the stair head. They stand while the dial is on and the court is not clear (the fight), and are down otherwise (720 units under
 * their place, no collision), moving over 30 steps. Their places are read once from the actors themselves. */
static const char* const cb_ids[5] = {"court-bar-1", "court-bar-2", "court-bar-3", "court-bar-4", "court-bar-5"};
static void cb_create(wwhd_actor_handle h, void* u, u32 r) { (void)h; (void)u; (void)r; }
static void cb_execute(wwhd_actor_handle h, void* u, f32 dt) { (void)h; (void)u; (void)dt; }
static const wwhd_actor_behavior_v1 cb_b = {32, 1, 0, cb_create, cb_execute, 0, 0, 0};
static void court_bars(void) {
    static int reg, t = 30, n; static u32 seen; static f32 bx[5], by[5], bz[5], cr[5], ch[5]; u32 p = (u32)wwhd_play_get(), i = WWHD_GAME_DATA(0x101F84DC, u32); wwhd_actor_handle h[5]; int k, up; f32 y;
    if (!reg) { reg = 1; for (k = 0; k < 5; k++) wwhd_actor_register(cb_ids[k], &cb_b); }
    if (!p || !i || !same(p + WWHD_GAME_INFO_OFFSET(0x5134), ISLE)) { seen = 0; return; }
    for (n = 0; n < 5; n++) { h[n] = wwhd_actor_find(cb_ids[n]); if (!h[n]) break; }
    if (!n) return;
    if (seen != (u32)h[0]) { int got = 0; seen = (u32)h[0]; for (k = 0; k < n; k++) { g_st.size = sizeof g_st; g_st.version = 1; if (wwhd_actor_get(h[k], &g_st)) { got++; bx[k] = g_st.position.x; by[k] = g_st.position.y; bz[k] = g_st.position.z; cr[k] = g_st.collision_radius; ch[k] = g_st.collision_height; } } t = 30; if (got < n) { seen = 0; return; } }   /* read again next step until all bars answer */
    up = wwhd_dSv_info_c_isSwitch(i + 0x20, DIAL_SWITCH, 0) && !wwhd_dSv_info_c_isSwitch(i + 0x20, CLEAR_SWITCH, 0);
    if (up && t > 0) t--; else if (!up && t < 30) t++;
    y = -720.f * (f32)t / 30.f;
    { static int last = -1; int st_ = t == 0 ? 1 : t == 30 ? 0 : -1; if (st_ >= 0 && st_ != last) { last = st_; say_i(st_ ? "isle: court bars up: n, first bar x z" : "isle: court bars down: n, first bar x z", n, (int)bx[0], (int)bz[0]); } }   /* diag (e15n: the Armos down the gate stair) */
    for (k = 0; k < n; k++) { u32 ok_ = wwhd_actor_set_position(h[k], bx[k], by[k] + y, bz[k]); wwhd_actor_set_collision(h[k], t == 0 ? cr[k] : 1.f, t == 0 ? ch[k] : 1.f, t == 0 ? WWHD_ACTOR_COLLISION_ENABLED : 0);   /* e15n: flags 0 is no collision; the bars only stop the Armos when enabled */ { static u8 told; if (!ok_ && !told) { told = 1; wwhd_log("isle: the port refused a court bar's place"); } } }   /* standing: their own cylinder; down: a token one, as the gate does */
}
/* what plays where: 0 nothing (the sea, the dungeon: their own music), 1 the island outside the wall, 2 inside the wall's ring (design/out/layout.json) */
static int area_of(u8* l) {
    u32 p = (u32)wwhd_play_get(); f32 dx, dz; if (!p) return 0; if (!same(p + WWHD_GAME_INFO_OFFSET(0x5134), ISLE) && !same(p + WWHD_GAME_INFO_OFFSET(0x5134), ISLE_WARM)) return 0;
    dx = *(volatile f32*)(l + 0x314) - WALL_X; dz = *(volatile f32*)(l + 0x31C) - WALL_Z; return dx * dx + dz * dz < WALL_R * WALL_R ? 2 : 1;
}
WWHD_HOOK_RETURN(WWHD_ADDR_daPy_Execute, isle_step, (u8* l)) { static int told,
    music; { u32 p = (u32)wwhd_play_get(); int w = 0; if (p && same(p + WWHD_GAME_INFO_OFFSET(0x5134),
    ISLE_WARM)) w = 1; else if (p && same(p + WWHD_GAME_INFO_OFFSET(0x5134),
    "sea") && *(volatile s8*)(l + 0x326) == 14) w = 2; else if (p && same(p + WWHD_GAME_INFO_OFFSET(0x5134), ISLE)) w = 3; story_tick(w,
    l); }   /* the story helper's: 1 found (after Ophion), 2 the homecoming on the platform */ if (!music) { static const char* id[5] = {"gate-1", "gate-2",
    "gate-3", "gate-4", "gate-5"}; int k; music = 1; isle_music_init(); sl_register(); for (k = 0; k < 5; k++) if (!wwhd_actor_register(id[k],
    &bars_b)) wwhd_log("isle: no behaviour for a gate actor"); } sky_music_area(area_of(l)); { u32 pp = (u32)wwhd_play_get(); isle_on = pp && same(pp + WWHD_GAME_INFO_OFFSET(0x5134),
    ISLE); isle_lx = *(volatile f32*)(l + 0x314); isle_lz = *(volatile f32*)(l + 0x31C); st_tick++; } { static int on_w, logged; u32 pp = (u32)wwhd_play_get(),
    gi_ = WWHD_GAME_DATA(0x101F84DC, u32); if (pp && gi_ && same(pp + WWHD_GAME_INFO_OFFSET(0x5134),
    ISLE_WARM)) { if (++on_w == 60 && logged < 3) { logged++; say_i("isle: on the thawed island, the clock (hour x100) x z",
    (int)(*(volatile f32*)(gi_ + 0x44) / 15.f * 100.f), (int)*(volatile f32*)(l + 0x314),
    (int)*(volatile f32*)(l + 0x31C)); } } else on_w = 0; }   /* the proof of the evening clock: the hour 2 s after each of the first three arrivals */ { u32 pe = (u32)wwhd_play_get(); if (pe && *(volatile u8*)(pe + WWHD_GAME_INFO_OFFSET(0x51D0) + 0xC2)) ev_calm = 0; else if (ev_calm < 100000) ev_calm++; } gate(l);
#if COURT_BARS
    court_bars();
#endif
     pairs(); if (isle_test_aids()) sl_step((u32)l); restart_check((u32)l); if (isle_test_aids()) { u32 gs = WWHD_GAME_DATA(0x101F84DC, u32), pl = (u32)wwhd_play_get();   /* the bots' test aid (switches 62/63: a lit spot near / close) on the island's own stages only: the switch block is the current stage's, and in the Rime Observatory 62 is lampwarden-down and 63 layout-2 (try 5: the Lampwarden's chest never came) */
      if (gs && pl && (same(pl + WWHD_GAME_INFO_OFFSET(0x5134), ISLE) || same(pl + WWHD_GAME_INFO_OFFSET(0x5134), ISLE_WARM))) { if (st_tick - sl_near_t < 3) wwhd_dSv_info_c_onSwitch(gs + 0x20, 63, 0); else if (wwhd_dSv_info_c_isSwitch(gs + 0x20, 63, 0)) wwhd_dSv_info_c_offSwitch(gs + 0x20, 63, 0); if (st_tick - sl_close_t < 3) wwhd_dSv_info_c_onSwitch(gs + 0x20, 62, 0); else if (wwhd_dSv_info_c_isSwitch(gs + 0x20, 62, 0)) wwhd_dSv_info_c_offSwitch(gs + 0x20, 62, 0); } } if (!warm && (ophion_beaten() || wwhd_quest_state("wren") >= 4)) warm = 1; if (warm && !told) { told = 1; wwhd_log("isle: Ophion is beaten (switch 40): the island is thawed from now on"); } redirect(); lift_off((u32)l); flight((u32)l); ledge_guard((u32)l); }
