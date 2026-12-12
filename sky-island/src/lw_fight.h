/* SPDX-License-Identifier: MPL-2.0
 * lw_fight.h: the Lampwarden's fight with the Snuffer model (included by lampwarden.c). Frames are 30 a second.
 *   entrance  he rises with his back to Link, turns his head, the lanterns on the walls catch fire, he bows (once per save; a button skips it).
 *   round 1   he glides over the channel towards Link; calm times with or without his mist, then one attack, then 4 s without mist:
 *             1 the thrown light, 2 the pole sweep (Link close to the edge), 3 the snuffer stroke (Link stood still there for 3 s).
 *             The Boomerang brings him down while there is no mist (in 2 and 3 after their blow). Up to STRIKES sword blows a fall;
 *             after HITS_1 in all his snuffer flies off and the lanterns go out.
 *   round 2   he throws his three flames over the channel and waits in the dark. 4 two flames dive at Link one after the other, then all three
 *             hang in a row for 5 s. A flame the Boomerang strikes is small and blue for 3 s; all three blue at once turn to ice and he falls.
 *             After HITS_2 blows he dies: three lights go from his mouth to the Great Lamp. The chest and the doors come only after that.
 *   fair      one attack at a time, each with its warning; none while Link is in an event, in the water, or within 5 s of a hit. */
#include "lampwarden_data.h"

/* ---- the numbers ---- */
#define STRIKES 3                    /* sword blows in one fall, then he gets up */
#define HITS_1 9
#define HITS_2 6
#define DAZED_N 210
#define HIT_WAIT 150                 /* no new attack this long after Link was hurt */
#define AFTER_RISE 60                /* no sweep or stroke this long after he got up */
#define THIN_AFTER 120               /* after an attack's start, at least */
#define EDGE_X (CH_X - 150.0f)       /* the hall's edge (25.5 m) */
#define HALL_X0 1400.0f              /* in the hall he and his fall stay inside these */
#define HALL_X1 2400.0f
#define HALL_Z0 (-5680.0f)
#define HALL_Z1 (-4320.0f)
#define HALL_LIFT (-40.0f)           /* he hangs a little lower there */
#define NEAR_EDGE 250.0f
#define STILL_R 100.0f
#define STILL_N 90
#define GLIDE_V (GLIDE_SPEED / 30.0f)
#define BANK_Z0 (-5300.0f)           /* he falls only between these (the hanging lanterns) */
#define BANK_Z1 (-4700.0f)
#define CAST_AIM 34
#define CAST_OUT 39
#define CAST_FLY 36
#define SWEEP_ON 38
#define SWEEP_OFF 45
#define SLAM_AIM 24
#define SLAM_ON 48
#define SLAM_OFF 52
#define SLAM_AHEAD 325.0f
#define SWELL_N 30
#define DIVE_N 30
#define HOME_N 24
#define DIVE_GAP 38
#define ROW_N 150
#define EMBER_N 90
#define HINT_1 2700                  /* the last resort, a line of text: after 90 s of a round without a fall, once a round */
#define HINT_2 2700
#define SKIP_FROM 20
#define FLAME_GLOW 1.3f               /* 1: as painted in any light, 4: white */
#define LIGHT_GLOW 1.2f              /* his lantern; up to 2.8 as the warning of the thrown light */
#define SW_SEEN 41                   /* lw-seen: the entrance has been shown in this save */

/* ---- the clips ---- */
typedef const short (*Pts)[LWP_N][3];
typedef struct { const char* name; s16 n, loop; Pts pts; const f32 (*way)[3]; } Clip;
enum { C_IDLE, C_GLIDE_L, C_GLIDE_R, C_MIST, C_CAST, C_LAUGH, C_SWEEP, C_SLAM, C_FALL, C_DAZED, C_HIT_L, C_HIT_R, C_RISE, C_HAT, C_SEND, C_DARK, C_POINT, C_FALL2, C_DAZED2, C_HIT2, C_RISE2, C_ENTER, C_DEATH, C_VANISH, C_APPEAR, C_SCARE, C_VANISH2, C_APPEAR2, C_SCARE2, C_SCARE2B };
static const Clip clips[] = {
    {"idle", LWF_IDLE, 1, lw_pts_idle, 0}, {"glide_l", LWF_GLIDE_L, 1, lw_pts_glide_l, 0}, {"glide_r", LWF_GLIDE_R, 1, lw_pts_glide_r, 0}, {"mist", LWF_MIST, 1, lw_pts_mist, 0},
    {"cast", LWF_CAST, 0, lw_pts_cast, 0}, {"laugh", LWF_LAUGH, 0, lw_pts_laugh, 0}, {"sweep", LWF_SWEEP, 0, lw_pts_sweep, lw_way_sweep}, {"slam", LWF_SLAM, 0, lw_pts_slam, lw_way_slam},
    {"fall", LWF_FALL, 0, lw_pts_fall, lw_way_fall}, {"dazed", LWF_DAZED, 1, lw_pts_dazed, 0}, {"hit_l", LWF_HIT_L, 0, lw_pts_hit_l, 0}, {"hit_r", LWF_HIT_R, 0, lw_pts_hit_r, 0}, {"rise", LWF_RISE, 0, lw_pts_rise, lw_way_rise},
    {"hat_off", LWF_HAT_OFF, 0, lw_pts_hat_off, lw_way_hat_off}, {"send", LWF_SEND, 0, lw_pts_send, lw_way_send}, {"dark", LWF_DARK, 1, lw_pts_dark, 0}, {"point", LWF_POINT, 0, lw_pts_point, 0},
    {"fall2", LWF_FALL2, 0, lw_pts_fall2, lw_way_fall2}, {"dazed2", LWF_DAZED2, 1, lw_pts_dazed2, 0}, {"hit2", LWF_HIT2, 0, lw_pts_hit2, 0}, {"rise2", LWF_RISE2, 0, lw_pts_rise2, lw_way_rise2},
    {"entrance", LWF_ENTRANCE, 0, lw_pts_entrance, lw_way_entrance}, {"death", LWF_DEATH, 0, lw_pts_death, 0},
    {"vanish", LWF_VANISH, 0, lw_pts_vanish, 0}, {"appear", LWF_APPEAR, 0, lw_pts_appear, 0}, {"scare", LWF_SCARE, 0, lw_pts_scare, 0},
    {"vanish2", LWF_VANISH2, 0, lw_pts_vanish2, 0}, {"appear2", LWF_APPEAR2, 0, lw_pts_appear2, 0}, {"scare2", LWF_SCARE2, 0, lw_pts_scare2, 0}, {"scare2b", LWF_SCARE2B, 0, lw_pts_scare2b, 0}};

enum { S_WAIT, S_ENTER, S_CARD, S_CALM, S_CAST, S_SWEEP, S_SLAM, S_LAUGH, S_FALL, S_DAZED, S_RISE, S_HAT, S_SEND, S_DARK, S_FALL2, S_DAZED2, S_RISE2, S_DEATH, S_DONE, S_VANISH, S_GONE, S_APPEAR, S_FRIGHT /* new states at the end: the numbers are in saves and in the test bot */ };
enum { F_AWAY, F_LIGHT, F_RING, F_SENT, F_ROW, F_SWELL, F_DIVE, F_HOME, F_EMBER, F_ICE, F_SOUL };   /* what a flame's actor is just now */
enum { Z_LANTERN = 1, Z_BODY = 2, Z_SWEEP = 4, Z_SLAM = 8 };      /* the manifest's hit zones: lantern, body; the pole's foot twice (radius 0.45 and 0.90 m), they only attack */

typedef struct {
    wwhd_actor_handle h, mist, fl[3];
    u32 state, phase, strikes, hits, clip, zmask, amask, blocked, seen, autoplay, only, skip, falls[3], hurt, by[5], waited;
    int f, cf, thin, calm, rise_wait, still, hit_t, last, dazed, dives, gap, blown, card_f, logged, attacks, side, mat2, fell_at, misted, wide, kept, slow, hint, hinted;
    u32 rootb, mistb[2]; f32 root_s, lift, gloom, thr, thr_want, thr_at[3]; int gone, away, lamp, hall, since, ghosts, spot, row, nrow, fake, behind, fright, repick, flinch, cry_f; f32 face, nface; f32 nx, nz; int fs[3], ft[3], dive_k, slip_t, yawed, fl_up, spark_on;
    f32 x, y, z, hx, hz, yaw, yaw_want, vz, way[3], t, mist_k, mist_y, sx, sz, split_z, aim[3], from[3][3], to[3][3], at[3][3], slip[3], vyaw, vx, bob, goal, glow, spark[3], fl_k, fl_down, last_strike, scale_now[3], at_l[3];
    u32 life, mist_on, lflash, fflash[3], pulse[3], boned[3], root[3], adr, kadr, fadr[3];
} Warden;
static Warden W;
static void say(const char* m) { if (rime_logging()) wwhd_log(m); }
static void say_i(const char* m, int v) { if (rime_logging()) wwhd_log_int(m, v); }

/* ---- Link ---- */
static u32 link_life(void) { u32 i = save_info(); return i ? *(volatile u16*)(i + 0x22) : 0; }
static int link_wet(const f32 lk[3]) { return lk[1] < HALL_Y - 8.0f; }
static int fair(void) { f32 lk[3]; return link_here(lk) && !event_running() && !link_wet(lk) && lk[1] > HALL_Y - 8.0f && W.hit_t >= HIT_WAIT && link_life() > 0; }
WWHD_GAME_INFO_MEMBER(0x5CD8);
#define AIMING (0x1000u | 0x2000u | 0x4000u | 0x20000u | 0x80000u | 0x200000u | 0x400000u)
static int link_aiming(void) { u32 play = (u32)wwhd_play_get(); return play && (*(volatile u32*)(play + WWHD_GAME_INFO_OFFSET(0x5CD8)) & AIMING) != 0; }

/* The game judges a shield by the way a blow moves, and the pole comes from the side: the raised shield towards him would not stop it. So it is judged
 * here: shield up and turned to him within 65 degrees. Not the stroke from above: its ring says "away from here". */
static int guards(const f32 lk[3], f32 tx, f32 tz) {
    u32 l = link_actor(); f32 d; if (!l || !wwhd_daPy_lk_c__checkPlayerGuard((void*)l)) return 0;
    d = yaw_to(lk[0], lk[2], tx, tz) - (f32)*(volatile s16*)(l + 0x32A) * (360.0f / 65536.0f); while (d > 180.0f) d -= 360.0f; while (d < -180.0f) d += 360.0f; return d < 65.0f && d > -65.0f;
}

/* ---- shake, hit stop, splashes (as ophion.c) ---- */
WWHD_GAME_INFO_MEMBER(0x599C);
WWHD_GAME_FUNC(0x025CB374, s32, lw_start_shock, (u32 vibration, s32 strength, s32 flags, void* dir));
static void shake(int strength) { static f32 up[3] = {0, 1, 0}; u32 play = (u32)wwhd_play_get(); if (play) lw_start_shock(play + WWHD_GAME_INFO_OFFSET(0x599C), strength, -0x21, up); }
static void hit_stop(int frames) { WWHD_GAME_DATA(0x101EACB7, u8) = (u8)frames; }
WWHD_GAME_FUNC(0x025A847C, u32, lw_particle, (u32 control, u32 group, u32 id, void* pos, void* angle, void* scale, u32 alpha, u32 callback, s32 setup, u32 prm, u32 env, u32 scale2d));
WWHD_GAME_INFO_MEMBER(0x5AB0);   /* mpParticle (0x4810 in the play part alone, which begins 0x12A0 in: with that offset nothing was ever started) */
/* Every effect is kept for a moment and started from Link's step (lampwarden_step) */
typedef struct { u32 id, group; f32 p[3], size; s16 yaw; s16 frames; u8 ripple, scaled; } Fx;
static Fx fxq[32]; static u32 fxn;
static void fx_add(u32 group, u32 id, f32 x, f32 y, f32 z, f32 size, f32 yaw, int ripple, int frames) {
    Fx* e; if (fxn >= 32) return; e = &fxq[fxn++]; e->group = group; e->id = id; e->p[0] = x; e->p[1] = y; e->p[2] = z; e->size = size; e->yaw = (s16)(s32)(yaw * (65536.0f / 360.0f)); e->ripple = (u8)ripple; e->frames = (s16)frames;
}
WWHD_GAME_FUNC(0x0255F554, void, lw_sword_flush, (f32* pos, s32 on));
static void fx_flush(void) {   /* from Link's step */
    static f32 p[3], s[3]; static s16 ang[4]; u32 play = (u32)wwhd_play_get(), c = play ? *(volatile u32*)(play + WWHD_GAME_INFO_OFFSET(0x5AB0)) : 0, i, e; if (!c) return;
    for (i = 0; i < fxn; i++) {
        Fx* q = &fxq[i]; p[0] = q->p[0]; p[1] = q->p[1]; p[2] = q->p[2]; s[0] = s[1] = s[2] = q->size; ang[0] = ang[2] = 0; ang[1] = q->yaw;
        e = lw_particle(c, q->group, q->id, p, q->yaw ? ang : 0, q->size > 0 ? s : 0, 255, q->ripple ? (u32)&WWHD_GAME_DATA(0x1047B2E4, u8) : 0, -1, 0, 0, 0);
        if (!e) say_i("lampwarden: no particle", (int)q->id); else if (q->frames) *(volatile s32*)(e + 0x5C) = q->frames;
        if (q->id == 0x10) lw_sword_flush(p, 1);
    }
    fxn = 0;
}
static void splash(u32 id, f32 x, f32 y, f32 z, f32 size, int ripple, int frames) { fx_add(ripple ? 5 : 1, id, x, y, z, size, 0, ripple, frames); }

/* The SDK's "beacon-sparkle" does not exist in this stage (measured: no emitter), so the game's common ones by id (slice-f run partprobe1 shows them) */
enum { FX_STAR = 0x27B /* the yellow star of a stunning hit */, FX_STREAKS = 0x0D /* orange streaks of a blow */, FX_SPARKS = 0x11 /* a bomb's sparks, endless: give it frames */, FX_DOTS = 0x309, FX_DEFEAT = 0x43C /* an enemy's purple puff */ };
static void fx(u32 id, f32 x, f32 y, f32 z, f32 size, int frames) { fx_add(0, id, x, y, z, size, 0, 0, frames); }
/* ---- where he is ---- */
static f32 rad(f32 d) { return d * (PI / 180.0f); }
static int frame_of(void) { const Clip* c = &clips[W.clip]; int f = W.cf; return c->loop ? f % c->n : f < c->n ? f : c->n - 1; }
static void turned(const f32 p[3], f32 out[3]) { f32 s = sine(rad(W.yaw)), c = sine(rad(W.yaw) + PI / 2); out[0] = c * p[0] + s * p[2]; out[1] = p[1]; out[2] = -s * p[0] + c * p[2]; }
static void at_point(int which, f32 out[3]) {
    const short* q = clips[W.clip].pts[frame_of()][which]; f32 p[3] = {(f32)q[0], (f32)q[1], (f32)q[2]};
    turned(p, out); out[0] += W.x; out[1] += W.y; out[2] += W.z;
}
#define SLIP_N 12                    /* a clip with a way of its own starts where he is: what is left of the last way fades in this time */
static f32 clampf(f32 v, f32 a, f32 b) { return v < a ? a : v > b ? b : v; }
static f32 soft(f32 k) { return k <= 0 ? 0 : k >= 1 ? 1 : k * k * (3.0f - 2.0f * k); }
static void play(u32 c, int blend) {
    if (clips[c].way) { f32 k = soft((f32)W.slip_t / SLIP_N); int i; for (i = 0; i < 3; i++) W.slip[i] = W.way[i] + W.slip[i] * k - clips[c].way[0][i]; W.slip_t = SLIP_N; }
    W.clip = c; W.cf = 0;
    if (!wwhd_actor_play(W.h, clips[c].name, (f32)blend / 30.0f, 1.0f, 0, WWHD_PLAY_RESTART | (clips[c].loop ? WWHD_PLAY_LOOP : 0))) say("lampwarden: a clip was refused");
}
static f32 wrap180(f32 d) { while (d > 180.0f) d -= 360.0f; while (d < -180.0f) d += 360.0f; return d; }
static void turn_to(f32 want, f32 most) {   /* degrees. Over the channel he faces the hall (270) within 55, with his flames in a row their side (W.face); else in the hall he may look anywhere */
    f32 d = want, base = W.hall ? W.face : 270.0f;
    if (!W.hall || W.phase == 2) d = base + clampf(wrap180(want - base), -55.0f, 55.0f);
    d = clampf(wrap180(d - W.yaw) * 0.18f, -most, most); W.vyaw += clampf(d - W.vyaw, -most * 0.2f, most * 0.2f); W.yaw += W.vyaw; W.yawed = 1;   /* he starts and stops turning gently */
    if (W.yaw < 0) W.yaw += 360.0f; if (W.yaw >= 360.0f) W.yaw -= 360.0f;
}
static f32 dir_x(f32 yaw) { return sine(rad(yaw)); }
static f32 dir_z(f32 yaw) { return sine(rad(yaw) + PI / 2); }
static f32 toward(f32 v, f32 want, f32 most) { f32 d = want - v; return v + (d > most ? most : d < -most ? -most : d); }
static void ease(f32* x, f32* v, f32 want, f32 most) { f32 w = clampf((want - *x) * 0.2f, -most, most); *v += clampf(w - *v, -most * 0.2f, most * 0.2f); *x += *v; }   /* as toward(), without a jerk at either end */
static void place(void) {
    const Clip* c = &clips[W.clip]; f32 w[3];
    if (c->way) { const f32* q = c->way[frame_of()]; W.way[0] = q[0]; W.way[1] = q[1]; W.way[2] = q[2]; }
    if (!W.yawed) { W.vyaw *= 0.75f; W.yaw += W.vyaw; } W.yawed = 0;
    { f32 k = soft((f32)W.slip_t / SLIP_N), p[3]; int i; if (W.slip_t > 0) W.slip_t--; for (i = 0; i < 3; i++) p[i] = W.way[i] + W.slip[i] * k; turned(p, w); }
    W.x = W.hx + w[0]; W.z = W.hz + w[2]; W.y = HOVER_Y + W.lift + w[1];
    if (W.state != S_ENTER) W.lift = toward(W.lift, W.hall && (W.state == S_CALM || W.state == S_CAST || W.state == S_APPEAR || W.state == S_VANISH || W.state == S_FRIGHT) && W.phase == 1 ? HALL_LIFT : 0, 2.5f);
    W.bob = toward(W.bob, W.state == S_CALM || W.state == S_DARK || W.state == S_LAUGH ? 10.0f : 0.0f, 0.6f); W.y += W.bob * sine(W.t * 2.0f);   /* the bobbing comes and goes */
    if (W.state == S_WAIT) W.y = HOVER_Y - 560.0f;                /* under the dark water */
    if (W.state == S_DONE || W.gone) W.y = AWAY_Y;
    wwhd_actor_set_position(W.h, W.x, W.y, W.z);
    wwhd_actor_set_rotation(W.h, 0, W.yaw, (f32)W.state * (360.0f / 65536.0f) + 0.002f);   /* the roll (0.1 degrees at most) says which state he is in: the test bot reads it, as a player reads the clip */
}
static void sfx_play(int s) { f32 p[3]; at_point(lws[s].at == P_LANTERN ? LWP_LANTERN : lws[s].at == P_FOOT ? LWP_FOOT : LWP_HEAD, p); sfx_at(s, p); }
static int mist_thick(void) { return W.mist_on && (W.state == S_CALM || W.state == S_LAUGH); }
static void place_mist(void) {   /* it rises from the water and sinks back in half a second */
    if (!W.mist) return;
    W.mist_k = toward(W.mist_k, mist_thick() ? 1.0f : 0.0f, 1.0f / 15.0f);
    W.thr = toward(W.thr, W.thr_want, 1.0f / 6.0f);
    {   /* the same model has the thread of smoke he is drawn into, and comes out of */
        static wwhd_bone_pose b[2]; int i, thread = W.thr > 0; if (!W.mistb[0]) { W.mistb[0] = wwhd_actor_bone(W.mist, "cloud"); W.mistb[1] = wwhd_actor_bone(W.mist, "thread"); wwhd_actor_play(W.mist, "idle", 0, 1.0f, 0, WWHD_PLAY_LOOP); }
        for (i = 0; i < 2; i++) b[i] = (wwhd_bone_pose){.bone = W.mistb[i], .flags = WWHD_BONE_SCALE, .weight = 1.0f, .rotation = {0, 0, 0, 1}, .scale = i ? W.thr : thread ? 0 : 1.0f};
        if (W.mistb[0] && (thread || W.mist_k > 0)) wwhd_actor_pose(W.mist, b, 2);
        if (thread) wwhd_actor_set_position(W.mist, W.thr_at[0], W.thr_at[1], W.thr_at[2]); else wwhd_actor_set_position(W.mist, W.x, W.mist_k > 0 ? W.y - 40.0f - 260.0f * (1.0f - W.mist_k) : AWAY_Y, W.z);
        wwhd_actor_set_rotation(W.mist, 0, thread ? W.t * 90.0f : W.t * 25.0f, 0);
    }
}
static int flying(void); static void flame_scale(int k, f32 s); static void cpy3(f32* a, const f32* b);
/* the flash on a strike: every part burns out to white and comes back (glow 0 .. 4); the lantern alone when the Boomerang hits it; a flame put out alone flares once */
static const struct { const char* m; f32 glow; } shades[] = {{"robe", .12f}, {"cape", .12f}, {"bits", .12f}, {"lining", .12f}, {"brass", .2f}, {"snuffer", .2f}, {"cage", .2f}, {"mask", .2f}, {"shard", .2f}, {"skull", .35f}, {"light", LIGHT_GLOW}, {"eyes", 1.5f}};
/* the same curve and values as Ophion's (boss/fight4_next/ophion_look.h): a strike full at once and gone in 7 steps, a strong one in 10, a round's last swells 4 steps and takes 20 */
enum { FL_HIT, FL_HARD, FL_LAST, FL_LANTERN };
static void flash_apply(void) {
    f32 k = W.fl_k > 1 ? 1 : W.fl_k; u32 i;
    for (i = 0; i < sizeof shades / sizeof shades[0]; i++) { wwhd_actor_material_glow(W.h, shades[i].m, shades[i].glow + (3.2f - shades[i].glow) * k); wwhd_actor_material_color(W.h, shades[i].m, 1 + 1.5f * k, 1 + 1.4f * k, 1 + 1.0f * k); }
}
static void flash(int kind) {
    W.fl_k = kind == FL_LAST ? 0.6f : kind == FL_LANTERN ? 0.5f : 1.0f; W.fl_up = kind == FL_LAST ? 4 : 0; W.fl_down = kind == FL_LAST ? 0.05f : kind == FL_HARD ? 0.1f : 0.15f; flash_apply();
}
static void flashes(void) {
    int k;
    if (W.fl_k > 0) { if (W.fl_up > 0) { W.fl_k += 0.1f; if (--W.fl_up <= 0) W.fl_k = 1; } else W.fl_k -= W.fl_down; if (W.fl_k < 0) W.fl_k = 0; flash_apply(); }
    if (W.lflash) { f32 u = (f32)(--W.lflash) / 10.0f; wwhd_actor_material_glow(W.h, "light", LIGHT_GLOW + (4.0f - LIGHT_GLOW) * u); wwhd_actor_material_glow(W.h, "cage", .2f + 3.8f * u); }
    for (k = 0; k < 3; k++) if (W.fflash[k]) { W.fflash[k]--; wwhd_actor_material_glow(W.fl[k], "ember", 1.0f + 0.75f * (f32)W.fflash[k]); flame_scale(k, 1.0f + 0.12f * (f32)W.fflash[k]); }
}
static void sparks(const f32 q[3], const f32 lk[3], int strong) {   /* a strike's red streaks, turned to Link; a fall's third and a round's last have the game's big critical flash too (cc_at_check makes it on the last blow) */
    if (strong) fx_add(0, 0x10, q[0], q[1], q[2], 0, 0, 0, 0); fx_add(0, 0x0D, q[0], q[1], q[2], strong ? 2.0f : 1.2f, yaw_to(q[0], q[2], lk[0], lk[2]), 0, 0);
}
/* what can be struck, what hurts */
static void zones(void) {
    u32 m = 0;
    if (W.state == S_CALM || W.state == S_LAUGH) m = Z_BODY | (mist_thick() ? 0 : Z_LANTERN);
    if (W.state == S_CAST || (W.state == S_SWEEP && W.f > SWEEP_OFF) || (W.state == S_SLAM && W.f > SLAM_OFF)) m = Z_BODY | Z_LANTERN;
    if (W.state == S_DAZED || W.state == S_DAZED2) m = Z_BODY | Z_LANTERN;
    if ((W.state == S_APPEAR && W.cf >= 8) || W.state == S_FRIGHT) m = Z_BODY | Z_LANTERN;   /* the reward for who finds him at once */
    if (m != W.zmask) { W.zmask = m; wwhd_actor_hit_zones(W.h, m); }
}
static void attack(u32 m) { if (m != W.amask) { W.amask = m; wwhd_actor_attack_zones(W.h, m, 2); } }
/* the parts shown: round 1, round 2, the flames on his head */
static void parts(int r1, int snuffer, int skull, int flames) {
    static const char* const one[] = {"mask", "cage", "light"}; static const char* const fl[] = {"flame1", "flame2", "flame3"}; int k, m = r1 | snuffer << 1 | skull << 2 | flames << 3 | 16;
    if (m == W.mat2) return; W.mat2 = m;
    for (k = 0; k < 3; k++) wwhd_actor_material_show(W.h, one[k], (u32)r1);
    wwhd_actor_material_show(W.h, "shard", (u32)snuffer); wwhd_actor_material_show(W.h, "snuffer", (u32)snuffer); wwhd_actor_material_show(W.h, "skull", (u32)skull);
    for (k = 0; k < 3; k++) wwhd_actor_material_show(W.h, fl[k], (u32)flames);
}

/* A mod actor without lines still asks to be "checked" (its attention flags), and a fighting one is a lock target while it lives, the ring on the floor too.
 * The flags are the game's own (+0x39C): they go off where there is nothing to check or to strike. */
static s32 same_actor(u32 a, const f32* p) { return *(volatile s16*)(a + 8) == 0x7FFE && *(volatile f32*)(a + 0x314) == p[0] && *(volatile f32*)(a + 0x318) == p[1] && *(volatile f32*)(a + 0x31C) == p[2]; }
static u32 judge(u32 a, u32 p) { return same_actor(a, (const f32*)p) ? a : 0; }
static void attention(wwhd_actor_handle h, u32* at, u32 flags) {   /* 0: none; 4: an enemy to lock on */
    static wwhd_actor_state_v1 st; static f32 p[3]; st.size = sizeof st; st.version = 1;
    if (!h || !wwhd_actor_get(h, &st)) return;
    p[0] = st.position.x; p[1] = st.position.y; p[2] = st.position.z;
    if (!*at || !same_actor(*at, p)) { *at = wwhd_fopAcIt_Judge((u32)judge, (u32)p); if (*at) say("lampwarden: an actor's attention found"); }
    if (*at) { *(volatile u32*)(*at + 0x39C) = flags; if (flags) *(volatile u8*)(*at + 0x38A) = 42; }   /* the game's distance class 42: the whole hall, on every side of Link (3, a common enemy's, gives nothing behind his back) */
}

static void stopped(const f32 lk[3], const f32 p[3], int n) {
    fx(FX_STREAKS, lk[0] + (p[0] - lk[0]) * 0.4f, lk[1] + 70.0f, lk[2] + (p[2] - lk[2]) * 0.4f, 1.2f, 0); say_i("lampwarden: the shield stopped attack", n); say_i("  step", (int)wwhd_logic_step());
}
/* ---- the flames' actors: one burns, or is an ember, ice, the ring on the floor ---- */
static void flame_look(int k, const char* part) {
    static const char* const all[] = {"flame", "ember", "ice", "ring"}; int i;
    for (i = 0; i < 4; i++) { wwhd_actor_material_show(W.fl[k], all[i], part && streq(all[i], part)); }
    wwhd_actor_material_glow(W.fl[k], "flame", FLAME_GLOW);
}
static void flame_scale(int k, f32 s) {
    static wwhd_bone_pose p; if (!W.fl[k]) return;
    if (!W.root[k]) W.root[k] = wwhd_actor_bone(W.fl[k], "root");
    if (!W.root[k] || W.scale_now[k] == s) return;
    W.scale_now[k] = s; p = (wwhd_bone_pose){.bone = W.root[k], .flags = s == 1.0f ? 0 : WWHD_BONE_SCALE | WWHD_BONE_ROTATE | WWHD_BONE_REPLACE, .weight = 1.0f, .rotation = {0, 0, 0, 1}, .scale = s};
    wwhd_actor_pose(W.fl[k], &p, 1);
}
static void flame_play(int k, const char* clip, int loop) { wwhd_actor_play(W.fl[k], clip, 0.1f, 1.0f, 0, WWHD_PLAY_RESTART | (loop ? WWHD_PLAY_LOOP : 0)); }
static void set3(f32* a, f32 x, f32 y, f32 z) { a[0] = x; a[1] = y; a[2] = z; }
static void cpy3(f32* a, const f32* b) { a[0] = b[0]; a[1] = b[1]; a[2] = b[2]; }
/* round 2: his three flames hang in a row at one of three places: over the channel, before the hall's far wall, before the door's wall. c: the row's middle, yaw: the side they look to,
 * he stands 1.3 m before the middle and hangs 1.4 m behind that (the way of "send") */
static void row_home(int r, f32* x, f32* z, f32* yaw) {
    if (r == 0) { *x = CH_X; *z = W.split_z; *yaw = 270.0f; } else if (r == 1) { *x = 1900.0f; *z = -5470.0f; *yaw = 0.0f; } else { *x = 1900.0f; *z = -4530.0f; *yaw = 180.0f; }
}
static void row_place(int k, f32 out[3]) {   /* side by side, drifting a little */
    f32 s = sine(W.t * 0.9f + 2.1f * (f32)k), x, z, yaw, dx, dz, along = WISP_APART * (f32)(k - 1) + 45.0f * s, out_ = 130.0f + 25.0f * sine(W.t * 1.3f + (f32)k); row_home(W.row, &x, &z, &yaw); dx = dir_x(yaw); dz = dir_z(yaw);
    if (W.row) out_ -= 10.0f;
    out[0] = x - dx * out_ + (W.row ? along : 0); out[1] = WISP_Y + 22.0f * s; out[2] = z - dz * out_ + (W.row ? 0 : along);
}
static void flame_to(int k, int s) {
    W.fs[k] = s; W.ft[k] = 0; if (!W.fl[k]) return;
    if (s != F_RING) flame_scale(k, 1.0f);
    switch (s) {
    case F_AWAY: wwhd_actor_attack_cancel(W.fl[k]); flame_look(k, "flame"); break;
    case F_LIGHT: case F_SENT: case F_SOUL: flame_look(k, "flame"); flame_play(k, s == F_SENT ? "idle" : "dive", 1); break;
    case F_RING: flame_look(k, "ring"); flame_play(k, "idle", 1); break;
    case F_ROW: flame_look(k, "flame"); flame_play(k, "idle", 1); break;
    case F_SWELL: flame_play(k, "swell", 0); break;
    case F_DIVE: flame_play(k, "dive", 1); wwhd_actor_attack_begin(W.fl[k]); break;
    case F_HOME: wwhd_actor_attack_cancel(W.fl[k]); flame_play(k, "dive", 1); break;
    case F_EMBER: wwhd_actor_attack_cancel(W.fl[k]); flame_look(k, "ember"); flame_play(k, "stun", 1); break;
    case F_ICE: flame_look(k, "ice"); flame_play(k, "death", 0); break;
    }
}
/* a flight: from a to b in n frames, `up` high in the middle */
static int flight(int k, const f32* a, const f32* b, int n, f32 up) {
    f32 u = (f32)W.ft[k] / (f32)n; if (u > 1) u = 1;
    set3(W.at[k], a[0] + (b[0] - a[0]) * u, a[1] + (b[1] - a[1]) * u + 4.0f * up * u * (1 - u), a[2] + (b[2] - a[2]) * u);
    return W.ft[k] >= n;
}
/* a flame on its way to Link meets the raised shield (turned to him, to the flame or to where it came from: close by, his lantern is well to the side): it bounces off and goes home */
static int bounced(int k) {
    f32 lk[3], dx, dy, dz; if (!link_here(lk)) return 0;
    dx = W.at[k][0] - lk[0]; dz = W.at[k][2] - lk[2]; dy = W.at[k][1] - lk[1] - 65.0f; if (dx * dx + dy * dy + dz * dz > 105.0f * 105.0f || !(guards(lk, W.from[k][0], W.from[k][2]) || guards(lk, W.x, W.z) || guards(lk, W.at[k][0], W.at[k][2]))) return 0;
    wwhd_actor_attack_cancel(W.fl[k]); cpy3(W.to[k], W.at[k]); sfx_at(LWS_CLANG, W.at[k]); shake(2); return 1;
}
static void flames(void) {
    f32 p[3]; int k;
    for (k = 0; k < 3; k++) {
        if (!W.fl[k]) continue;
        W.ft[k]++;
        switch (W.fs[k]) {
        case F_AWAY: set3(W.at[k], CH_X, AWAY_Y, START_Z - 60.0f * (f32)(k + 1)); break;
        case F_LIGHT:                                                              /* the thrown light: out, and home to the lantern */
            if (W.ft[k] <= CAST_FLY) { flight(k, W.from[k], W.to[k], CAST_FLY, 60.0f); if (bounced(k)) { stopped(W.to[k], W.to[k], 1); W.ft[k] = CAST_FLY; } }
            else { int t = W.ft[k]; if (t == CAST_FLY + 1) wwhd_actor_attack_cancel(W.fl[k]); at_point(LWP_LANTERN, p); W.ft[k] = t - CAST_FLY; if (flight(k, W.to[k], p, CAST_FLY, 90.0f)) { t = -1; flame_to(k, F_AWAY); if (W.phase == 1 && W.state < S_HAT) wwhd_actor_material_show(W.h, "light", 1); } if (t > 0) W.ft[k] = t; }
            break;
        case F_RING: {
            f32 u = clampf((f32)(W.f - 10) / 35.0f, 0, 1); cpy3(W.at[k], W.aim); W.at[k][1] = HALL_Y + 5.0f; flame_scale(k, 2.3f - 1.4f * u);
            if (W.f > SLAM_OFF + 6 || W.state != S_SLAM) flame_to(k, F_AWAY);
            break; }
        case F_SENT: row_place(k, p); if (flight(k, W.from[k], p, 34, 70.0f)) flame_to(k, F_ROW); break;
        case F_ROW: {   /* a spark of show_way() reached it: it flares once. Smaller than the swelling before a dive, and it stays in its place */
            f32 u = (f32)W.pulse[k] / 12.0f; row_place(k, W.at[k]); if (W.pulse[k]) { W.pulse[k]--; wwhd_actor_material_glow(W.fl[k], "flame", FLAME_GLOW + 1.2f * u); flame_scale(k, 1.0f + 0.16f * u); if (!W.pulse[k]) flame_scale(k, 1.0f); }
            break; }
        case F_SWELL: wwhd_actor_material_glow(W.fl[k], "flame", FLAME_GLOW + 1.2f * (f32)W.ft[k] / (f32)SWELL_N); row_place(k, W.at[k]); W.at[k][1] += (f32)W.ft[k]; if (W.ft[k] >= SWELL_N) { f32 lk[3]; cpy3(W.from[k], W.at[k]); if (link_here(lk)) set3(W.to[k], lk[0], lk[1] + 45.0f, lk[2]); else cpy3(W.to[k], W.at[k]); flame_to(k, F_DIVE); sfx_at(LWS_FLY, W.at[k]); say_i("lampwarden: a flame dives; step", (int)wwhd_logic_step()); } break;
        case F_DIVE: if (flight(k, W.from[k], W.to[k], DIVE_N, 35.0f)) flame_to(k, F_HOME); else if (bounced(k)) { stopped(W.to[k], W.to[k], 4); flame_to(k, F_HOME); } break;
        case F_HOME: row_place(k, p); if (flight(k, W.to[k], p, HOME_N, 80.0f)) flame_to(k, F_ROW); break;
        case F_EMBER: {                                                            /* blue for 3 s, then its neighbour lights it again */
            row_place(k, p); W.at[k][0] = toward(W.at[k][0], p[0], 14.0f); W.at[k][1] = toward(W.at[k][1], p[1] - 25.0f, 14.0f); W.at[k][2] = toward(W.at[k][2], p[2], 14.0f);
            if (W.ft[k] >= EMBER_N - 12 && (W.ft[k] & 3) == 0) { int j, n = -1; for (j = 0; j < 3; j++) if (j != k && W.fs[j] == F_ROW) n = j; if (n >= 0) { f32 u = (f32)(W.ft[k] - EMBER_N + 12) / 12.0f; fx(FX_STAR, W.at[n][0] + (W.at[k][0] - W.at[n][0]) * u, W.at[n][1] + 20.0f, W.at[n][2] + (W.at[k][2] - W.at[n][2]) * u, 0.5f, 0); } }
            if (W.ft[k] >= EMBER_N) { say_i("lampwarden: a flame burns again", k + 1); sfx_at(LWS_LIGHT, W.at[k]); flame_to(k, F_ROW); }
            break; }
        case F_ICE: {
            f32 t = (f32)W.ft[k], y = W.from[k][1] - 0.9f * t * t; f32 low = W.row ? HALL_Y + 6.0f : WATER_Y; int down = y < low;
            if (down && W.boned[k] == 0) { W.boned[k] = 1; if (W.row) { fx(FX_DOTS, W.at[k][0], low + 10.0f, W.at[k][2], 0.8f, 0); se_at(0x69DE, W.at[k], 0); } else { splash(0x23, W.at[k][0], WATER_Y, W.at[k][2], 0.7f, 0, 2); splash(0x3D, W.at[k][0], WATER_Y + 3.0f, W.at[k][2], 0.8f, 1, 0); sfx_at(LWS_ICE_SPLASH, W.at[k]); } }
            W.at[k][1] = down ? (W.row ? low : WATER_Y + 2.0f + 4.0f * sine(t * 0.12f + (f32)k)) : y;
            if (W.ft[k] > 120) { W.at[k][1] -= (f32)(W.ft[k] - 120) * 2.0f; if (W.ft[k] > 150) flame_to(k, F_AWAY); }
            break; }
        case F_SOUL: if (flight(k, W.from[k], W.to[k], 42, 130.0f)) { fx(FX_DOTS, W.to[k][0], W.to[k][1], W.to[k][2], 2.0f, 0); sfx_at(k == 0 ? LWS_LAMP : LWS_LIGHT, W.to[k]); flame_to(k, F_AWAY); } break;
        }
        wwhd_actor_set_position(W.fl[k], W.at[k][0], W.at[k][1], W.at[k][2]);
    }
}
/* "Throw here": the same mark as Ophion's lamps and lanterns have (a blue ring with four arrows), from his model oph_light: one more actor of it in this room,
 * lw_marks; its four marks are placed at the lantern (round 1, while it can be struck) and at the three flames (round 2, while they hang in a row). Once the
 * player has done it they are faint */
static int cam_on; static unsigned long long cam_step;
enum { MK_BONES = 21, MK_MARK = 12 };
static struct { wwhd_actor_handle h; u32 bone[MK_BONES], shown; f32 k[4], faint[2], x, y, z; } K;
static wwhd_bone_pose mk_pose[MK_BONES];
static void mark_put(u32 i, f32 x, f32 y, f32 z, f32 turn, f32 scale) {
    wwhd_bone_pose* p = &mk_pose[i]; p->bone = K.bone[i]; p->flags = WWHD_BONE_MOVE | WWHD_BONE_ROTATE | WWHD_BONE_SCALE | WWHD_BONE_REPLACE | WWHD_BONE_ACTOR_SPACE; p->weight = 1;
    p->rotation[0] = p->rotation[2] = 0; p->rotation[1] = sine(turn * 0.5f); p->rotation[3] = sine(turn * 0.5f + PI / 2); p->translation[0] = x - K.x; p->translation[1] = y - K.y; p->translation[2] = z - K.z; p->scale = scale;
}
static void marks_create(wwhd_actor_handle h, void* d, u32 reason) {
    static const char* const part[3] = {"sea", "floor", "wall"}; static char n[12]; u32 q, k; (void)d; (void)reason; wwhd_actor_set_collision(h, 5, 5, 0); K.h = h; K.shown = 1; K.x = CH_X; K.y = HALL_Y; K.z = -5000.0f; wwhd_actor_set_position(h, K.x, K.y, K.z);
    for (q = 0; q < 4; q++) {
        for (k = 0; k < 3; k++) { const char* s = part[k]; u32 i = 5; n[0] = 'l'; n[1] = 'i'; n[2] = 't'; n[3] = (char)('0' + q); n[4] = '_'; while (*s) n[i++] = *s++; n[i] = 0; K.bone[3 * q + k] = wwhd_actor_bone(h, n); }
        n[0] = 'm'; n[1] = 'a'; n[2] = 'r'; n[3] = 'k'; n[4] = (char)('0' + q); n[5] = 0; K.bone[MK_MARK + 2 * q] = wwhd_actor_bone(h, n); n[5] = '_'; n[6] = 's'; n[7] = 't'; n[8] = 'a'; n[9] = 'r'; n[10] = 0; K.bone[MK_MARK + 2 * q + 1] = wwhd_actor_bone(h, n);
    }
    K.bone[20] = wwhd_actor_bone(h, "flare");
}
static void marks_execute(wwhd_actor_handle h, void* d, f32 dt) {
    static const char* const m[4] = {"mark0", "mark1", "mark2", "mark3"}; f32 lk[3], p[3], a, n, beat = 0.5f + 0.5f * sine(W.t * 3.2f); u32 q, i, any = 0; int here = link_here(lk); (void)d; (void)dt; attention(h, &W.kadr, 0);
    for (i = 0; i < MK_BONES; i++) mark_put(i, K.x, K.y, K.z, 0, 0);
    for (q = 0; q < 4; q++) {
        int row = W.state == S_DARK && W.fs[0] == F_ROW && W.fs[1] == F_ROW && W.fs[2] == F_ROW, on = here && !cam_on && wwhd_logic_step() <= cam_step + 2 && (q < 3 ? row : W.phase == 1 && (W.zmask & Z_LANTERN) && W.state != S_DAZED), learned = q < 3 ? W.falls[2] : W.falls[1];
        K.k[q] += ((on ? 1.0f : 0) - K.k[q]) * 0.2f; if (K.k[q] < 0.02f) { K.k[q] = 0; continue; } any = 1;
        if (q < 3) { cpy3(p, W.at[q]); p[1] += 20.0f; } else at_point(LWP_LANTERN, p);
        if (here) { f32 dx = lk[0] - p[0], dz = lk[2] - p[2]; n = sqrt_f(dx * dx + dz * dz) + 1.0f; p[0] += dx / n * (q < 3 ? 30.0f : 55.0f); p[2] += dz / n * (q < 3 ? 30.0f : 55.0f); a = yaw_to(p[0], p[2], lk[0], lk[2]); } else a = 270.0f;
        mark_put(MK_MARK + 2 * q, p[0], p[1], p[2], rad(a - (225.0f - 90.0f * (f32)q)), K.k[q] * (0.36f + 0.05f * beat) * (learned ? 0.85f : 1.0f));      /* mark q of the model looks at its middle from 45 + 90 q degrees */
        { f32 b = learned ? 0.45f : 1.0f; wwhd_actor_material_color(h, m[q], b, b, b); }
    }
    if (any || K.shown) wwhd_actor_pose(h, mk_pose, MK_BONES); K.shown = any;
}
/* Round 2 explains itself: while the three hang in a row and nobody attacks, a spark goes from Link to the first flame, on to the second and the third and back to
 * him: the way the Boomerang takes when it has all three. Until it has been done once */
static void show_way(const f32 lk[3]) {
    static const s16 at[5] = {0, 16, 26, 36, 54}; int c, i, k; f32 a[3], b[3], p[3], u;
    if (W.state != S_DARK || W.falls[2] || W.dives > 0 || W.gap <= 0 || W.gap > ROW_N - 6 || W.fs[0] != F_ROW || W.fs[1] != F_ROW || W.fs[2] != F_ROW) return;
    c = (ROW_N - 6 - W.gap) % 72; i = 0; while (i < 4 && c >= at[i + 1]) i++;
    if (i == 4) return;
    set3(a, lk[0], lk[1] + 90.0f, lk[2]); cpy3(b, a); if (i > 0) { cpy3(a, W.at[i - 1]); a[1] += 25.0f; } if (i < 3) { cpy3(b, W.at[i]); b[1] += 25.0f; }
    if (i > 0 && c == at[i]) W.pulse[i - 1] = 12;
    u = (f32)(c - at[i]) / (f32)(at[i + 1] - at[i]); for (k = 0; k < 3; k++) p[k] = a[k] + (b[k] - a[k]) * u;
    if (c % 6 == 0) fx(FX_STAR, p[0], p[1], p[2], 0.6f, 0); else if (c % 3 == 0) fx(FX_STAR, p[0], p[1], p[2], 0.28f, 0);   /* the running star is the big one, what it leaves behind small */
}
static int embers(void) { return (W.fs[0] == F_EMBER) + (W.fs[1] == F_EMBER) + (W.fs[2] == F_EMBER); }
static int flying(void) { int k; for (k = 0; k < 3; k++) if (W.fs[k] == F_SWELL || W.fs[k] == F_DIVE || W.fs[k] == F_HOME) return 1; return 0; }

/* ---- the camera of the entrance and the death, the pad shut meanwhile ---- */
static int cam_on; static u32 pad_buttons; static unsigned long long cam_step;   /* the last step he ran: were he gone in the middle of a scene, the pad and the camera go back */
WWHD_GAME_FUNC(0x0259169C, void, lw_hud_show, (void));      /* the hearts and buttons, as the game's own scenes put them away */
WWHD_GAME_FUNC(0x025916C4, void, lw_hud_hide, (void));
static void cam(const f32 eye[3], const f32 at[3], f32 fovy) {
    u32 b = (u32)wwhd_dCam_getBody(); volatile f32 *c, *e; int i; if (!b) return;
    c = (volatile f32*)(b + 0x10); e = (volatile f32*)(b + 0x1C); *(volatile u8*)(b + 4) = 0; for (i = 0; i < 3; i++) { c[i] = at[i]; e[i] = eye[i]; } *(volatile f32*)(b + 0x38) = fovy; if (!cam_on) lw_hud_hide(); cam_on = 1;
}
static void cam_back(void) { u32 b; if (!cam_on) return; cam_on = 0; lw_hud_show(); b = (u32)wwhd_dCam_getBody(); if (b) *(volatile u8*)(b + 4) = 1; }
static void cam_watch(void) { if (cam_on && wwhd_logic_step() > cam_step + 4) { say("lampwarden: a scene without him: the camera goes back"); cam_back(); } }   /* from Link's step */
void ophion_pad(wwhd_input_state* s);   /* a mod has one filter: Ophion's scenes come first */
static void pad(wwhd_input_state* s) { ophion_pad(s); if (!cam_on || wwhd_logic_step() > cam_step + 4) return; pad_buttons = s->buttons; s->buttons = 0; s->lx = s->ly = s->rx = s->ry = 0; }

/* ---- states ---- */
static void to(u32 s) { W.state = s; W.f = 0; say_i("lampwarden: state", (int)s); say_i("  step", (int)wwhd_logic_step()); }
static void calm(int mist) {
    u32 r = wwhd_random(); to(S_CALM); attack(0); W.mist_on = mist && !W.blown && W.thin <= 0; W.calm = 60 + (int)(r % 90u); W.calm += W.mist_on ? 20 : 0;
    play(W.mist_on ? C_MIST : C_IDLE, 12); if (W.mist_on) sfx_play(LWS_PUFF);
}
static void begin(u32 s, u32 clip, int n) { to(s); play(clip, 6); W.goal = W.hz; W.mist_on = 0; W.thin = THIN_AFTER; W.last = n; W.misted = 0; W.since++; W.attacks++; W.by[n]++; say_i("lampwarden: attack", n); say_i("  step", (int)wwhd_logic_step()); }
static void fall(void) {
    int k; say_i("lampwarden: struck, he falls; step", (int)wwhd_logic_step());
    for (k = 0; k < 3; k++) if (W.fs[k] == F_LIGHT || W.fs[k] == F_RING) flame_to(k, F_AWAY);
    wwhd_actor_material_show(W.h, "light", 1); wwhd_actor_material_glow(W.h, "light", LIGHT_GLOW); attack(0); W.mist_on = 0; W.strikes = 0; W.falls[1]++; om_stun(1); to(S_FALL); play(C_FALL, 2);
    { f32 p[3], lk[3]; at_point(LWP_LANTERN, p); cpy3(W.at_l, p); fx(FX_STAR, p[0], p[1], p[2], 1.5f, 0); if (link_here(lk)) { cpy3(W.spark, p); W.spark_on = 1; } } sfx_play(LWS_STRUCK); se_at(0x2833, W.at_l, 0x44); W.lflash = 10; flash(FL_LANTERN); hit_stop(3);
}
static void fell2(void) {
    int k; say_i("lampwarden: all three flames are out: he falls; step", (int)wwhd_logic_step()); for (k = 0; k < 3; k++) if (W.fs[k] != F_AWAY) { cpy3(W.from[k], W.at[k]); W.boned[k] = 0; flame_to(k, F_ICE); }
    sfx_play(LWS_ICE); sfx_play(LWS_HURT); flash(FL_HIT); hit_stop(4); W.strikes = 0; W.falls[2]++; om_stun(1); to(S_FALL2); play(C_FALL2, 2);
}
static void strike(void) {
    int last;
    if (W.t - W.last_strike < 0.4f) return;
    W.last_strike = W.t; ++W.strikes; ++W.hits; last = W.hits >= (W.phase == 1 ? HITS_1 : HITS_2);
    say_i("lampwarden: struck by the sword, in this fall", (int)W.strikes); say_i("  in this round", (int)W.hits); say_i("  step", (int)wwhd_logic_step());
    {   /* as the game's own enemies (cc_at_check; a78562a3c0d526563's numbers for both bosses): sound, spark, stop, shake; a fall's third is a strong one */
        f32 p[3], lk[3]; int strong = W.strikes >= STRIKES; at_point(LWP_HEAD, p); if (link_here(lk)) { f32 dx = W.x - lk[0], dz = W.z - lk[2], m = sqrt_f(dx * dx + dz * dz) + 1.0f; set3(p, lk[0] + dx / m * 45.0f, lk[1] + 140.0f, lk[2] + dz / m * 45.0f); }   /* over the blade, outside his robe and clear of Link's head: lower it was hidden (seen in pictures) */
        se_at(last ? 0x2828 : strong ? 0x2806 : 0x2803, p, last ? 0 : 0x20); cpy3(W.spark, p); W.spark_on = strong || last ? 2 : 1; hit_stop(last ? 6 : strong ? 4 : 2); shake(last ? 8 : strong ? 4 : 3); flash(last ? FL_LAST : strong ? FL_HARD : FL_HIT);
    }
    sfx_play(LWS_HURT);
    if (last && W.phase == 1) { to(S_HAT); play(C_HAT, 2); sfx_play(LWS_HATFALL); say("lampwarden: the snuffer flies off: round 2"); }
    else if (last) { to(S_DEATH); play(C_DEATH, 2); sfx_play(LWS_DEATH); om_victory(); say_i("lampwarden: the last blow; step", (int)wwhd_logic_step()); say_i("  hits on Link in all", (int)W.hurt); }
    else { W.side = !W.side; play(W.phase == 2 ? C_HIT2 : W.side ? C_HIT_L : C_HIT_R, 1); if (W.strikes >= STRIKES && W.dazed > LWF_HIT_L) W.dazed = LWF_HIT_L; }
}
static void warden_hit(wwhd_actor_handle h, void* d, const wwhd_actor_hit_v1* hit) {
    (void)h; (void)d;
    if (rime_logging()) { wwhd_log_int("lampwarden: hit, zone", (int)hit->zone); wwhd_log_int("  weapon", (int)hit->weapon); }
    if (hit->weapon == WWHD_WEAPON_WIND && W.state == S_CALM && W.mist_on) { say("lampwarden: the Deku Leaf blows the mist away"); W.blown = 300; W.mist_on = 0; play(C_IDLE, 12); return; }
    if (hit->weapon == WWHD_WEAPON_BOOMERANG && W.state == S_APPEAR) say("lampwarden: caught while he unfolds");
    if (hit->weapon == WWHD_WEAPON_BOOMERANG && (W.zmask & Z_BODY) && W.phase == 2 && (W.state == S_APPEAR || W.state == S_FRIGHT)) { fell2(); return; }
    if (hit->weapon == WWHD_WEAPON_BOOMERANG && (W.zmask & Z_BODY) && W.phase == 1 && W.state != S_DAZED) {
        if (mist_thick()) {   /* lost in the mist: frost puffs, he laughs */
            f32 p[3]; if (W.state == S_LAUGH) return; say("lampwarden: the boomerang is lost in the mist"); at_point(LWP_LANTERN, p); splash(0x23, p[0], p[1], p[2], 0.9f, 0, 2); sfx_at(LWS_LOST, p); sfx_play(LWS_CHUCKLE);
            to(S_LAUGH); play(C_LAUGH, 6); return;
        }
        fall(); return;
    }
    if ((W.state == S_DAZED || W.state == S_DAZED2) && hit->weapon == WWHD_WEAPON_SWORD) strike();
}
static void fall_place(void) {   /* he falls 2.6 m forward: onto the bank, or in the hall where there is room, never into the water or a wall */
    if (W.hall) {   /* lying, his pole reaches 3.6 m farther: that has to fit between the walls too */
        f32 ux = dir_x(W.yaw), uz = dir_z(W.yaw), x0 = HALL_X0, x1 = HALL_X1, z0 = HALL_Z0, z1 = HALL_Z1; W.vyaw = 0;
        if (ux < 0) x0 = 1180.0f - ux * 360.0f; if (x0 < HALL_X0) x0 = HALL_X0; if (uz < 0) z0 = -5930.0f - uz * 360.0f; else z1 = -4070.0f - uz * 360.0f; if (z0 < HALL_Z0) z0 = HALL_Z0; if (z1 > HALL_Z1) z1 = HALL_Z1;
        ease(&W.hx, &W.vx, clampf(W.hx + ux * 260.0f, x0, x1) - ux * 260.0f, 16.0f); ease(&W.hz, &W.vz, clampf(W.hz + uz * 260.0f, z0, z1) - uz * 260.0f, 16.0f); return;
    }
    turn_to(270.0f, 9.0f); ease(&W.hz, &W.vz, clampf(W.hz, BANK_Z0, BANK_Z1), 16.0f); ease(&W.hx, &W.vx, CH_X, 9.0f);
}
static int wisp_index(wwhd_actor_handle h) { int k; for (k = 0; k < 3; k++) if (W.fl[k] == h) return k; return -1; }
static void wisp_hit(wwhd_actor_handle h, void* d, const wwhd_actor_hit_v1* hit) {
    int k = wisp_index(h); (void)d;
    if (k < 0 || W.state != S_DARK || hit->weapon != WWHD_WEAPON_BOOMERANG || W.fs[k] < F_ROW || W.fs[k] > F_HOME) return;
    say_i("lampwarden: a flame is struck", k + 1); say_i("  step", (int)wwhd_logic_step()); sfx_at(LWS_OUT, W.at[k]); flame_to(k, F_EMBER); W.fflash[k] = 5;
}

/* ---- round 1's choice ---- */
static void choose(const f32 lk[3]) {
    int near_edge = lk[0] > EDGE_X - NEAR_EDGE, level = lk[2] - W.hz < 260.0f && W.hz - lk[2] < 260.0f, a = 1;
    if (W.hall) {   /* in the hall: the sweep and the stroke for who is within 6.5 m, the light for who is farther */
        f32 dx = lk[0] - W.hx, dz = lk[2] - W.hz; u32 q = wwhd_random() % 100u; if (dx * dx + dz * dz < 650.0f * 650.0f) a = W.only ? (int)W.only : q < 45 ? 2 : q < 80 ? 3 : 1; else if (W.only > 1) { W.calm = 10; return; } if (a == W.last && !W.only && a > 1) a = 5 - a;
    } else if (W.only) { if (W.only == 1) a = 1; else if (near_edge) a = (int)W.only; else { W.calm = 15; return; } }
    else if (near_edge && level && W.rise_wait <= 0) { if (W.still >= STILL_N && W.last != 3) a = 3; else if (W.last != 2 || (wwhd_random() & 1)) a = 2; }
    if (a == 4) a = 1; W.face = W.yaw;
    cpy3(W.aim, lk); W.aim[1] = HALL_Y;
    if (a == 1) { begin(S_CAST, C_CAST, 1); sfx_play(LWS_W_CAST); }
    if (a == 2) { begin(S_SWEEP, C_SWEEP, 2); sfx_play(LWS_W_SWEEP); }
    if (a == 3) { begin(S_SLAM, C_SLAM, 3); sfx_play(LWS_W_SLAM); }
}
static void over_channel(const f32 lk[3], int here) {   /* round 1: he glides towards where Link stands, with a wide swing of his own */
    if (W.hall) {   /* he keeps about 4.8 m from Link, slowly */
        f32 dx = lk[0] - W.hx, dz = lk[2] - W.hz, m = sqrt_f(dx * dx + dz * dz) + 1.0f, v = here ? clampf((m - 480.0f) * 0.03f, -2.5f, 3.5f) : 0;
        W.vx += clampf(dx / m * v - W.vx, -0.3f, 0.3f); W.vz += clampf(dz / m * v - W.vz, -0.3f, 0.3f); W.hx = clampf(W.hx + W.vx, HALL_X0, HALL_X1); W.hz = clampf(W.hz + W.vz, HALL_Z0, HALL_Z1);
        if (here) turn_to(yaw_to(W.hx, W.hz, lk[0], lk[2]), 3.5f); return; }
    f32 want = clampf((here ? lk[2] : START_Z) + 190.0f * sine(W.t * 0.55f), CH_Z1 + 40.0f, CH_Z0 - 40.0f), v = clampf((want - W.hz) * 0.06f, -GLIDE_V, GLIDE_V);
    W.vz += clampf(v - W.vz, -0.35f, 0.35f); W.hz += W.vz; W.hx = toward(W.hx, CH_X, 6.0f);
    if (here) turn_to(yaw_to(W.hx, W.hz, lk[0], lk[2]), 2.5f);
}
static void hurt_check(void) {
    u32 l = link_life();
    if (l < W.life) { W.hurt++; W.hit_t = 0; say_i("lampwarden: Link is hurt, quarter hearts", (int)(W.life - l)); say_i("  by attack", W.last); say_i("  step", (int)wwhd_logic_step()); }
    else W.hit_t++;
    W.life = l;
}
static void blow_result(int n) {
    u32 r = wwhd_actor_attack_result(W.h);
    if (r) { say_i("lampwarden: the blow touched Link, result", (int)r); if ((r & WWHD_ATTACK_BLOCKED) && !W.blocked) { W.blocked = 1; sfx_play(LWS_CLANG); shake(2); say_i("lampwarden: the shield stopped attack", n); } }
}
static void after_attack(void) {   /* he is open for 4 s; but often, and mostly once he has fallen, he strikes again out of his mist first */
    if (W.phase == 1 && W.ghosts > 1 && W.since < 2 && wwhd_random() % 100u < (W.falls[1] ? 75u : 40u)) { W.thin = 0; calm(1); W.misted = 1; W.calm = 22 + (int)(wwhd_random() % 16u); return; }
    W.thin = THIN_AFTER; calm(0); W.calm = W.thin;
}
static void ended(u32 s) { (void)s; calm(1); }
#include "lw_ghost.h"

static void death_camera(const f32 lk[3]) {   /* from the side Link does not stand on; from 84 it tips up to the Great Lamp */
    static f32 s; f32 eye[3], at[3], u = clampf((f32)(W.f - 84) / 50.0f, 0, 1); u = u * u * (3 - 2 * u);
    if (W.f <= 1) s = lk[2] > W.z ? -1.0f : 1.0f;
    set3(eye, W.x - 430.0f - 60.0f * u, HALL_Y + 170.0f + 60.0f * u, W.z + s * 400.0f); set3(at, W.x + (3200.0f - W.x) * u, HALL_Y + 120.0f + 330.0f * u, W.z + (-5000.0f - W.z) * u); cam(eye, at, 50.0f);
}
static void hat_camera(const f32 lk[3]) {   /* he rises from where he lies, the snuffer flies, he goes back and burns */
    static f32 s; f32 eye[3], at[3], hd[3], yaw = W.hall ? W.yaw : 270.0f, dx = dir_x(yaw), dz = dir_z(yaw); at_point(LWP_HEAD, hd);
    if (W.f <= 1) s = (lk[0] - W.x) * dz - (lk[2] - W.z) * dx > 0 ? -1.0f : 1.0f;
    set3(eye, clampf(W.hx + dx * 780.0f + dz * s * 330.0f, 1200.0f, 2950.0f), HALL_Y + 150.0f, clampf(W.hz + dz * 780.0f - dx * s * 330.0f, -5860.0f, -4140.0f)); set3(at, hd[0] * 0.6f + W.hx * 0.4f, hd[1] - 30.0f, hd[2] * 0.6f + W.hz * 0.4f); cam(eye, at, 50.0f);
}

static void step_warden(void) {
    f32 lk[3] = {0, 0, 0}, p[3]; int here = link_here(lk), k;
    W.t += 1.0f / 30.0f; W.f++; W.cf++;
    if (W.thin > 0) W.thin--; if (W.rise_wait > 0) W.rise_wait--; if (W.blown > 0) W.blown--; if (W.card_f > 0) W.card_f++;
    if (W.state > S_WAIT && W.state != S_DONE) hurt_check();
    if (here) { f32 dx = lk[0] - W.sx, dz = lk[2] - W.sz; if (dx * dx + dz * dz > STILL_R * STILL_R) { W.sx = lk[0]; W.sz = lk[2]; W.still = 0; } else W.still++; }
    /* a player who has not found out in a while gets one line, once a round (nothing else changes) */
    if (W.hint > 0) W.hint--;
    if (W.state >= S_CALM && W.state <= S_LAUGH) W.slow++; else if (W.state == S_DARK) W.slow++; else if (W.state == S_FALL || W.state == S_FALL2 || W.state == S_HAT) W.slow = 0;
    if (W.slow > (W.phase == 1 ? HINT_1 : HINT_2) && !(W.hinted & W.phase) && here && !event_running()) { W.hinted |= (int)W.phase; W.hint = 180; say_i("lampwarden: the hint, round", (int)W.phase); }
    switch (W.state) {
    case S_WAIT:
        /* a save from the sky island's switch bug (try 5: its searchlight test aid turned switches 62 and 63 off in every stage):
         * hall-open is set only by the Lampwarden's defeat (and turned off when a fight begins), so hall-open without
         * lampwarden-down is a beaten Lampwarden whose switch was lost: it is set again, and the chest appears */
        if (!sw_on(SW_DOWN) && sw_on(SW_OPEN)) { sw_set(SW_DOWN, 1); say("lampwarden: hall-open on without lampwarden-down (the sky island's switch bug): he was beaten, lampwarden-down on again"); }
        if (sw_on(SW_DOWN)) { to(S_DONE); sw_set(SW_OPEN, 1); break; }
        if (event_running() || !here || lk[1] > HALL_Y + 150.0f) break;
        say_i("lampwarden: Link in the Lamp Works, the fight begins; step", (int)wwhd_logic_step()); sw_set(SW_OPEN, 0); music_logging(); W.life = link_life(); W.hit_t = HIT_WAIT;
        W.hx = CH_X; W.hz = START_Z; W.yaw = 270.0f; parts(1, 1, 0, 0);
        if (W.phase == 2) { parts(0, 0, 1, 1); W.row = 0; to(S_SEND); play(C_SEND, 0); om_round(2); break; }
        if (sw_on(SW_SEEN)) { om_start(); to(S_CARD); play(C_IDLE, 0); W.card_f = 1; }
        else { om_entrance(); to(S_ENTER); play(C_IDLE, 0); sfx_play(LWS_HUM); W.skip = 0; pad_buttons = 0; }
        break;
    case S_ENTER:
        entrance_step(lk); ghost_steps();
        if (W.f >= EN_END || (W.f > SKIP_FROM && (pad_buttons & 0xC00Cu))) {
            say_i("lampwarden: the entrance is over, at frame", W.f); sw_set(SW_SEEN, 1); if (W.f < EN_CARD) W.card_f = 1; om_start(); om_away(1); entrance_over(lk); W.thin = 90; gone(lk, 60);
        }
        break;
    case S_VANISH: case S_GONE: case S_APPEAR: case S_FRIGHT: ghost_state(lk, here); break;
    case S_CARD:
        wwhd_actor_camera_frame(W.h, INTRO_CAMERA, 0, INTRO_CAMERA_Y, 0, WWHD_CAMERA_LOCK);
        if (W.f >= 75) { W.thin = 90; calm(0); W.calm = 45; }
        break;
    case S_CALM:
        over_channel(lk, here);
        if (!W.mist_on && W.cf > 20) { f32 k = W.clip == C_IDLE ? 1.9f : 1.1f; u32 c = W.vz > k ? C_GLIDE_L : W.vz < -k ? C_GLIDE_R : C_IDLE; if (c != W.clip) play(c, 15); }
        if (--W.calm > 0) break;
        if (W.autoplay && W.attacks - W.fell_at >= 3) { say("lampwarden: autoplay strikes the lantern"); W.fell_at = W.attacks; fall(); break; }
        if (!fair()) { W.calm = 10; if (W.waited++ > 24 && W.mist_on) { W.waited = 0; calm(0); } break; }
        W.waited = 0; if (W.since > 0 && !W.mist_on && (W.since > 1 || W.hall || wwhd_random() % 4u)) { vanish(); break; }
        if (!W.hall && !W.mist_on && !W.misted && !W.only && !W.blown && W.attacks > 0 && wwhd_random() % 3u) { W.misted = 1; W.thin = 0; calm(1); break; }
        choose(lk);
        break;
    case S_CAST:
        if (!W.hall) W.hx = toward(W.hx, CH_X, 6.0f); W.hz += W.vz; W.vz *= 0.9f;
        if (W.f < CAST_AIM && here) turn_to(yaw_to(W.hx, W.hz, lk[0], lk[2]), 3.5f);
        if (W.f <= CAST_OUT) wwhd_actor_material_glow(W.h, "light", LIGHT_GLOW + 1.6f * clampf((f32)(W.f - 8) / 28.0f, 0, 1)); else if (W.f == CAST_OUT + 1) wwhd_actor_material_glow(W.h, "light", LIGHT_GLOW);
        if (W.f == CAST_AIM) { if (here) set3(W.aim, lk[0], lk[1] + 45.0f, lk[2]); }
        if (W.f == CAST_OUT) { at_point(LWP_LANTERN, W.from[0]); cpy3(W.to[0], W.aim); flame_to(0, F_LIGHT); wwhd_actor_attack_begin(W.fl[0]); wwhd_actor_material_show(W.h, "light", 0); sfx_play(LWS_FLY); say_i("lampwarden: the light leaves; step", (int)wwhd_logic_step()); }
        if (W.f >= LWF_CAST) after_attack();
        break;
    case S_SWEEP:
        if (W.hall) {   /* he comes to 3 m before Link while he swings back; from 26 on place and direction are fixed */
            if (W.f < 26 && here) { W.face = yaw_to(W.hx, W.hz, lk[0], lk[2]); W.nx = clampf(lk[0] - dir_x(W.face) * 300.0f, HALL_X0, HALL_X1); W.nz = clampf(lk[2] - dir_z(W.face) * 300.0f, HALL_Z0, HALL_Z1); }
            turn_to(W.face, 6.0f); ease(&W.hx, &W.vx, W.nx, 11.0f); ease(&W.hz, &W.vz, W.nz, 11.0f);
        } else { turn_to(270.0f, 5.0f); if (W.f < 26 && here) W.goal = clampf(lk[2], CH_Z1, CH_Z0); ease(&W.hz, &W.vz, W.goal, 9.0f); ease(&W.hx, &W.vx, CH_X, 6.0f); }
        if (W.f == 2) W.blocked = 0;
        if (W.f >= 16 && W.f < 36 && (W.f & 3) == 0) { at_point(LWP_FOOT, p); fx(FX_SPARKS, p[0], HALL_Y + 6.0f, p[2], 0.35f, 3); }
        if (W.f >= 16 && W.f < 37) { at_point(LWP_FOOT, p); se_hold(SE_SCRAPE, p); }
        if (W.f >= SWEEP_ON && W.f <= SWEEP_OFF) {
            int g = here && guards(lk, W.x, W.z); attack(g ? 0 : Z_SWEEP); at_point(LWP_FOOT, p);
            if (g && !W.blocked && (p[0] - lk[0]) * (p[0] - lk[0]) + (p[2] - lk[2]) * (p[2] - lk[2]) < 120.0f * 120.0f) { W.blocked = 1; sfx_play(LWS_CLANG); shake(2); stopped(lk, p, 2); }
        }
        if (W.f == SWEEP_ON) { sfx_play(LWS_SWING); say_i("lampwarden: the sweep hits from step", (int)wwhd_logic_step()); }
        if (W.f >= SWEEP_ON && W.f <= SWEEP_OFF) { at_point(LWP_FOOT, p); fx(FX_SPARKS, p[0], HALL_Y + 6.0f, p[2], 0.5f, 3); }
        if (W.f == SWEEP_OFF + 1) attack(0); if (W.f > SWEEP_ON && W.f <= SWEEP_OFF + 2) blow_result(2);
        if (W.f >= LWF_SWEEP) after_attack();
        break;
    case S_SLAM:
        if (W.hall) {   /* the ring is where the pole comes down: 3.25 m before him */
            if (W.f <= SLAM_AIM && here) {
                W.face = yaw_to(W.hx, W.hz, lk[0], lk[2]); W.nx = clampf(lk[0] - dir_x(W.face) * SLAM_AHEAD, HALL_X0, HALL_X1); W.nz = clampf(lk[2] - dir_z(W.face) * SLAM_AHEAD, HALL_Z0, HALL_Z1); W.face = yaw_to(W.nx, W.nz, lk[0], lk[2]);
                set3(W.aim, W.nx + dir_x(W.face) * SLAM_AHEAD, HALL_Y, W.nz + dir_z(W.face) * SLAM_AHEAD);
            }
            turn_to(W.face, 6.0f); ease(&W.hx, &W.vx, W.nx, 11.0f); ease(&W.hz, &W.vz, W.nz, 11.0f);
        } else {
        turn_to(270.0f, 5.0f);
        if (W.f <= SLAM_AIM && here) { set3(W.aim, clampf(lk[0], EDGE_X - 230.0f, EDGE_X - 95.0f), HALL_Y, clampf(lk[2], CH_Z1, CH_Z0)); }
        ease(&W.hz, &W.vz, W.aim[2], 11.0f); ease(&W.hx, &W.vx, W.aim[0] + SLAM_AHEAD, 11.0f); }
        if (W.f == 10) flame_to(1, F_RING);
        if (W.f == SLAM_ON - 3) sfx_play(LWS_SWING);
        if (W.f == SLAM_ON) { W.blocked = 0; attack(Z_SLAM); say_i("lampwarden: the stroke hits from step", (int)wwhd_logic_step()); say_i("  ring x", (int)W.aim[0]); say_i("  ring z", (int)W.aim[2]); if (here) { say_i("  link x", (int)lk[0]); say_i("  link z", (int)lk[2]); } }
        if (W.f == 50) { sfx_play(LWS_STROKE); shake(4); at_point(LWP_FOOT, p); fx(FX_SPARKS, p[0], HALL_Y + 8.0f, p[2], 1.2f, 3); if (!W.hall) splash(0x23, p[0], HALL_Y + 4.0f, p[2], 0.9f, 0, 2); }
        if (W.f == SLAM_OFF + 1) attack(0); if (W.f > SLAM_ON && W.f <= SLAM_OFF + 2) blow_result(3);
        if (W.f >= LWF_SLAM) after_attack();
        break;
    case S_LAUGH: over_channel(lk, here); if (W.f >= LWF_LAUGH) calm(1); break;
    case S_FALL:
        fall_place();
        if (W.f == 24) { shake(3); sfx_play(LWS_THUD); }
        if (W.f >= LWF_FALL) { to(S_DAZED); play(C_DAZED, 6); W.dazed = DAZED_N; }
        break;
    case S_DAZED: case S_DAZED2:
        W.dazed--; if (W.dazed > 12) { at_point(LWP_HEAD, p); p[1] += 60.0f; se_hold(SE_PIYO, p); }
        if (W.clip != C_DAZED && W.clip != C_DAZED2 && W.cf >= clips[W.clip].n) play(W.phase == 2 ? C_DAZED2 : C_DAZED, 6);
        if (W.autoplay && W.f > 30 && W.f % 20 == 0 && W.strikes < STRIKES) { strike(); if (W.state != S_DAZED && W.state != S_DAZED2) break; }
        if (W.dazed <= 0) { om_stun(0); to(W.phase == 2 ? S_RISE2 : S_RISE); play(W.phase == 2 ? C_RISE2 : C_RISE, 8); sfx_play(LWS_HUM); }
        break;
    case S_RISE: if (W.f >= LWF_RISE) { W.rise_wait = AFTER_RISE; W.thin = 30; W.still = 0; calm(0); W.calm = 35; W.since = 2; } break;
    case S_HAT:
        hat_camera(lk);
        if (!W.hall) turn_to(270.0f, 4.0f); if (W.f == 7) parts(0, 1, 1, 0); if (W.f == 32 && W.hall) { set3(p, W.hx - dir_x(W.yaw) * 60.0f, HALL_Y + 20.0f, W.hz - dir_z(W.yaw) * 60.0f); parts(0, 0, 1, 0); fx(FX_DOTS, p[0], p[1], p[2], 2.0f, 0); sfx_at(LWS_HATFALL, p); shake(2); } if (W.f == 36 && !W.hall) { set3(p, CH_X + 60.0f, WATER_Y, W.hz); sfx_at(LWS_HATSPLASH, p); splash(0x23, CH_X + 60.0f, WATER_Y, W.hz, 1.4f, 0, 3); shake(2); }
        if (W.f == 40) parts(0, 0, 1, 0);
        if (W.f == 58) { parts(0, 0, 1, 1); sfx_play(LWS_LIGHT); sfx_play(LWS_ROAR); shake(5); om_phase2(); W.phase = 2; W.hits = 0; }
        if (W.f >= LWF_HAT_OFF) { W.row = 0; W.ghosts = 0; W.split_z = clampf(W.hz, CH_Z1 + 330.0f, CH_Z0 - 330.0f); if (W.hall) { W.nrow = 0; vanish(); } else { to(S_SEND); play(C_SEND, 8); } }
        break;
    case S_SEND:
        turn_to(270.0f, 4.0f); ease(&W.hx, &W.vx, CH_X, 6.0f); W.split_z = clampf(W.split_z, CH_Z1 + 330.0f, CH_Z0 - 330.0f); ease(&W.hz, &W.vz, W.split_z, 6.0f);
        if (W.f == 35) { parts(0, 0, 1, 0); for (k = 0; k < 3; k++) { at_point(LWP_FLAME1 + k, W.from[k]); flame_to(k, F_SENT); } sfx_play(LWS_FLY); }
        if (W.f >= LWF_SEND) { to(S_DARK); play(C_DARK, 10); W.dives = 2; W.gap = 30; W.dive_k = -1; say_i("lampwarden: three flames over the channel, round z", (int)W.split_z); }
        break;
    case S_DARK: {
        int e = embers();
        if (here) turn_to(yaw_to(W.hx, W.hz, lk[0], lk[2]), 1.5f);
        if (W.clip == C_POINT && W.cf >= LWF_POINT) play(C_DARK, 10);
        if (W.autoplay && W.f > 420) { for (k = 0; k < 3; k++) flame_to(k, F_EMBER); e = 3; }
        if (e == 3) {
            fell2(); break;
        }
        if (flying()) { W.gap = W.dives > 0 ? DIVE_GAP : ROW_N; break; }
        if (--W.gap > 0) break;
        if (W.dives <= 0) { if (e) { W.gap = 12; break; } vanish(); break; }   /* nobody put them out: he takes them with him and is somewhere else */
        if (!fair() || e) { W.gap = 12; break; }
        {   /* the next dive: never the same flame twice running */
            int c = (int)(wwhd_random() % 3u); if (c == W.dive_k) c = (c + 1) % 3; if (W.fs[c] != F_ROW) { W.gap = 6; break; }
            W.dive_k = c; W.dives--; W.attacks++; W.by[4]++; W.last = 4; flame_to(c, F_SWELL); play(C_POINT, 7); sfx_play(LWS_W_DIVE); say_i("lampwarden: attack", 4); say_i("  step", (int)wwhd_logic_step()); W.gap = DIVE_GAP;
        }
        break; }
    case S_FALL2:
        fall_place(); if (W.f == 34) { shake(3); sfx_play(LWS_THUD); }
        if (W.f >= LWF_FALL2) { to(S_DAZED2); play(C_DAZED2, 6); W.dazed = DAZED_N; }
        break;
    case S_RISE2: if (W.f == 28) { parts(0, 0, 1, 1); sfx_play(LWS_LIGHT); sfx_play(LWS_ROAR); } if (W.f >= LWF_RISE2) vanish(); break;
    case S_DEATH:
        death_camera(lk);
        if (W.f == 12 || W.f == 21 || W.f == 30) { k = (W.f - 12) / 9; at_point(LWP_HEAD, W.from[k]); set3(W.to[k], 3200.0f, 130.0f, -5000.0f); flame_to(k, F_SOUL); sfx_play(k == 0 ? LWS_HEAVEN : LWS_LIGHT); }
        if (W.f == 100) for (k = -2; k <= 2; k++) rime_relay_floe(CH_X, WATER_Y, W.z + 230.0f * (f32)k, ROOM);   /* the channel freezes over for a while: only to look at */
        if (W.f == 100) sfx_play(LWS_ICE);
        if (W.f == 118) { fx(FX_DEFEAT, W.x, HALL_Y + 70.0f, W.z, 2.0f, 0); }
        if (W.f >= LWF_DEATH + 20) { cam_back(); to(S_DONE); sw_set(SW_DOWN, 1); sw_set(SW_OPEN, 1); say("lampwarden: gone; lampwarden-down and hall-open on"); say_i("  step", (int)wwhd_logic_step()); }
        break;
    default: break;
    }
    {   /* on the bank his body keeps Link out of his clothes; over the water he is slim */
        int wide = W.state == S_DAZED || W.state == S_DAZED2 || (W.state == S_DEATH && W.f < 90); if (here && lk[0] > W.x - 40.0f) wide = 0;   /* Link between him and the water: never pushed in */
        if (W.hall && W.state != S_DEATH) wide = W.state == S_DAZED || W.state == S_DAZED2; if (wide != W.wide) { W.wide = wide; wwhd_actor_set_collision(W.h, wide ? 110.0f : 50.0f, wide ? 120.0f : 50.0f, wide ? WWHD_ACTOR_COLLISION_ENABLED : 0); }
    }
    cry_step(); if (W.state != S_ENTER && W.state != S_HAT && W.state != S_DEATH) cam_back();
    if (W.spark_on) { sparks(W.spark, lk, W.spark_on == 2); W.spark_on = 0; }
    if (here) show_way(lk);
    place(); ghost_scale(); flames(); place_mist(); zones(); flashes();
    if (rime_logging() && (W.logged += 1) % 60 == 0) { wwhd_log_int("lampwarden: at state", (int)W.state); wwhd_log_int("  x", (int)W.x); wwhd_log_int("  y", (int)W.y); wwhd_log_int("  z", (int)W.z); wwhd_log_int("  attacks", W.attacks); wwhd_log_int("  hits on Link", (int)W.hurt); }
}

static void warden_create(wwhd_actor_handle h, void* d, u32 reason) {
    (void)d; if (reason == WWHD_ACTOR_RESTORED) { int k; W.h = h; W.mist = 0; W.adr = 0; W.kept = 1; W.rootb = W.mistb[0] = 0; W.root_s = 1; for (k = 0; k < 3; k++) { W.fl[k] = 0; W.root[k] = W.fadr[k] = 0; W.scale_now[k] = 1.0f; W.fflash[k] = W.pulse[k] = 0; } W.fl_k = 0; W.fl_up = 0; W.lflash = 0; flash_apply(); return; }   /* a save state: the handles are new, the fight goes on */
    __builtin_memset(&W, 0, sizeof W);
    W.h = h; W.root_s = 1; W.hx = CH_X; W.hz = START_Z; W.yaw = 270.0f; W.phase = 1; W.last_strike = -10.0f; W.zmask = 0xFF; W.amask = 0xFF; W.mist_k = 0; W.split_z = START_Z; W.dive_k = -1;
    W.autoplay = (u32)wwhd_config_bool("lw_autoplay", 0); W.only = (u32)wwhd_config_int("lw_attack", 0);
    if (wwhd_config_bool("lw_phase2", 0)) W.phase = 2;
    cam_back(); om_stop(0); wwhd_actor_set_collision(h, 50, 50, 0); attack(0); lamps_all(1); L.burst = 0; put_on = 0; W.row = 0; W.spot = -1; W.fake = -1;
    wwhd_actor_material_glow(h, "light", LIGHT_GLOW);
}
static void find_all(void) {
    static const char* const ids[3] = {"lw_wisp1", "lw_wisp2", "lw_wisp3"}; int k;
    if (!W.mist) W.mist = wwhd_actor_find("lw_mist");
    for (k = 0; k < 3; k++) if (!W.fl[k] && (W.fl[k] = wwhd_actor_find(ids[k])) != 0) { if (!W.kept) flame_to(k, F_AWAY); }
}
/* One target for the target button, where the danger comes from, so that the raised shield points there: his head; in the dark the flame that swells or dives, else one of the row.
 * Link's eyes and a Boomerang thrown with ZL go to the same place; the arrow stands over his hat, later over the candles (it stood inside his chest), or over the flame. */
static int dark_flame(void) {
    int k; if (W.state != S_DARK) return -1;
    for (k = 0; k < 3; k++) if (W.fs[k] == F_SWELL || W.fs[k] == F_DIVE || W.fs[k] == F_HOME) return k;
    if (W.fs[1] == F_ROW) return 1; return W.fs[0] == F_ROW ? 0 : W.fs[2] == F_ROW ? 2 : -1;
}
static void look_at_head(void) {
    f32 p[3], up; int i, k = dark_flame(); if (!W.adr) return;
    if (k >= 0) { if (W.fs[k] == F_DIVE || W.fs[k] == F_HOME) cpy3(p, W.from[k]); else cpy3(p, W.at[k]); if (W.fs[k] == F_HOME) row_place(k, p); up = 60.0f; } else { at_point(LWP_HEAD, p); up = W.phase == 1 ? 150.0f : 95.0f; }
    for (i = 0; i < 3; i++) { *(volatile f32*)(W.adr + 0x37C + 4 * (u32)i) = p[i]; *(volatile f32*)(W.adr + 0x390 + 4 * (u32)i) = p[i] + (i == 1 ? up : 0); }
}
static void warden_draw(wwhd_actor_handle h, void* d) { (void)h; (void)d; look_at_head(); }
static void warden_execute(wwhd_actor_handle h, void* d, f32 dt) { (void)h; (void)d; (void)dt; cam_step = wwhd_logic_step(); find_all(); step_warden();
    { f32 wet[3]; if (link_here(wet) && link_wet(wet)) { attention(W.h, &W.adr, 0); look_at_head(); if (W.state != S_WAIT) om_step(1.0f); return; } }   /* a target held in the water keeps Link from climbing out: none there */
    attention(W.h, &W.adr, W.state == S_CALM || W.state == S_CAST || W.state == S_SWEEP || W.state == S_SLAM || W.state == S_LAUGH || W.state == S_DAZED || W.state == S_DAZED2 || W.state == S_FALL || W.state == S_FALL2 || W.state == S_APPEAR || W.state == S_FRIGHT || dark_flame() >= 0 ? 4 : 0);
    look_at_head(); if (W.state != S_WAIT) om_step(1.0f); }
