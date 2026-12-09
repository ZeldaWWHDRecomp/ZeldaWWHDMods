/* SPDX-License-Identifier: MPL-2.0
 * ophion.c: the boss of the Rime Observatory, Ophion the Star-Eel (BOSS.md section 6). Built into the Rime Boomerang's mod.elf, which the
 * dungeon package carries; it acts only on the package's own SDK v3 actors "ophion", "oph_*" (R7 Warden's Ring, "stage:rime" room 7) and on
 * R7's crystal switches, so the item mod alone is unchanged.
 *
 * The arena: a water ring r 3..12 m round the dais (centre ARENA_X/Z, water WATER_Y). Between his attacks he is hidden: he swims deep under
 * the dark water, rings on the surface are all that shows. Before he comes up anywhere the water boils there for WARN_S with a sound.
 *   R1  breach (his head is up for 2 s), lunge (then he hangs with his chin on the stone), chain sweep (then a chain holds him at the edge):
 *       three openings. Freeze him there with the frost throw, strike the gem with the sword. 3 times.
 *   R2  his three star-lamps float over him: crystal switches (lamp1-3). Rime-locked within their time they freeze him; he surfaces as a chain
 *       of relay floes: run it, strike the gem. He answers with falling stars and the tail wave, never while a lamp is locked.
 *   R3  the dome goes dark and he shies from light: he never enters a quarter whose lantern (lantern1-4) burns, nor attacks out of it.
 *       Lunge, falling stars and, once a lantern burns, the frost breath from the dark toward the light (then he is out of breath: an opening).
 *       With three lit he is cornered and breaches in the last dark quarter. The last strike. Nobody lights one: a lantern sparks by itself.
 * No attack while Link is out on the water, the floes or the jetties' treads, in an event, or within HIT_WAIT_S of a hit.
 * Then he dies, in sight; when he has gone under, switch heart-dais (40) makes the heart chest appear; W3 waits for the chest. A room reload
 * starts again at R1, but out of swimming time the round is kept; switch 40 already on keeps him away.
 * The camera: the game's boss camera "WindBoss" with the forced lock-on (wwhd_actor_camera_frame, #778). The music: ophion_music.h. */
#include "wwhd_guest.h"
#include "wwhd/functions.h"
#include "wwhd/bindings.h"
#include "wwhd/data.h"
#include "wwhd/pose.h"
#include "ophion_body.h"
#include "ophion_mix.h"
#include "ophion_attacks.h"
#include "ophion_marks.h"
#ifndef OPHION_NO_MUSIC   /* the music (assets/ophion_music.rmc) */
#include "ophion_music.h"
__asm__(".section .rodata.om_data,\"a\",@progbits\n"
        ".balign 4\n.globl om_data\nom_data:\n.incbin \"../assets/ophion_music.rmc\", 2292\n.previous\n");
int rime_logging(void);
static void om_logging_on(void) { om_logging = (u32)rime_logging(); }
#else                    /* built without it: a silent fight */
static void om_logging_on(void) {}
static void om_start(void) {}
static void om_phase2(void) {}
static void om_victory(void) {}
static void om_step(f32 vol) { (void)vol; }
#endif

#ifndef OM_V2      /* the music's new calls (ophion_music.h defines OM_V2 when it has them): until then the old ones */
static void om_bed(void) {}
static void om_entrance(void) { om_start(); }
static void om_phase3(void) {}
static void om_stun(u32 on) { (void)on; }
static void om_round(u32 n) { om_start(); if (n > 1) om_phase2(); }
static void om_lantern(void) {}
static void om_stop(u32 frames) { (void)frames; }
static void om_game_fanfare(void) {}
#endif
#define RIME_BANKS_BODY
#include "rime_banks.h"
/* from mod.c */
void rime_light(u32 crystal, u32 on);      /* a crystal is hit as by the Boomerang; 0: it goes out again */
WWHD_GAME_FUNC(0x024438D4, void, set_out_power, (void* link, f32 power, s16 angle, s32 arg));      /* daPy_lk_c::setOutPower: the wind's push */
int rime_frost(void);
int rime_logging(void);
u32 rime_relay_floe(f32 x, f32 y, f32 z, s32 room);

/* ---- the arena (game units; R7 of the 0.9 stage, slice-d/tools/room_r7_ophion.py) ---- */
#define ARENA_X (-2311.0f)
#define ARENA_Z (-5320.0f)
#define WATER_Y 1360.0f
#define ARENA_HIDE 400.0f
#define RING 750.0f
#define SPEED 400.0f
#define ROOM 7
#define PI 3.14159265f
#define SW_HEART 40           /* heart-dais: the heart chest appears */
#define SW_LAMP0 46           /* lamp-1..3: 46, 47, 48 */
#define SW_LANTERN0 50        /* lantern-1..4: 50..53 */
#define SWIM_S 6.0f           /* R1: from one attack's end to the next one's start, the 2 s warning in it */
#define WARN_S 2.0f           /* the water boils that long where it will come up */
#define WAIT2_S 7.0f          /* R2: from one attack's end to the next one's start */
#define WAIT3_S 7.0f          /* R3 */
#define CAUGHT_S 4.2f         /* R1: a chain holds him at the edge */
#define PANT_S 3.0f           /* R3: out of breath */
#define TIRED_S 4.0f          /* R2: slow and low after the stars */
#define LANTERN_S 35.0f       /* R3: a lantern burns */
#define DEMO_S 40.0f          /* R3: so long without a lantern lit: the lantern scene again */
#define CORNER_S 2.0f         /* R3: three lanterns burn: the warning starts after this time with all three: time to catch the Boomerang and turn round */
#define HANG_S 2.6f           /* R1: the opening after a lunge */
#define HIT_WAIT_S 5.0f       /* no new warning within this time of a hit */
#define FREEZE_S 10.0f        /* a frozen head (P1, P3) */
#define LAMP_FREEZE_S 18.0f   /* the frozen chain (P2) */
#define STRIKES 5             /* at most so many strikes in an opening */
#define OPEN_S 5.0f           /* and so long after the first */
#define OPEN_WARN_S 1.2f      /* the ice cracks before he breaks free */
#define STRIKE_GAP 6          /* steps between two strikes that count */
#define DAIS_R 345.0f         /* the dais's step ring (room_r7_ophion.py R_STEP 340, its octagon's faces) */
#define WATER_R 1200.0f       /* the water ring and its jetties (their treads +13.8 .. +14.6): Link out there, about to lay or
                                 run floes, has the ring to himself; on the floor (+15) and on the dais it fights him */
#define FLOES_R 1050.0f       /* inside the jetties' first treads (r 10.6) */
#define HIDE_DEPTH 230.0f     /* P1, P3: how deep he swims between the breaches, under the opaque water */
#define DIVE_DEPTH 380.0f     /* Link out there: it swims this deep (under the floes and his runs) */

/* ---- the clips (boss-model/src/export.py): name, frames at 30 a second, loop ---- */
#define CAUGHT_DOWN_N 19      /* caught by the chain and frozen: his weight pulls the head down onto the dais's edge, the gem toward Link (until it was out of reach) */
#define CAUGHT_KNOCK 10
#define CLIPS(X) X(swim, 61, 1) X(breach, 151, 0) X(lunge, 79, 0) X(hang, 61, 1) X(snap, 25, 0) X(slip, 31, 0) X(slump, 19, 0) X(slump_out, 19, 0) \
    X(freeze, 19, 0) X(frozen, 61, 1) X(breakout, 41, 0) X(hurt, 25, 0) X(hurt_right, 25, 0) X(hurt_hard, 76, 0) X(death_thrash, 91, 0) X(death_sink, 121, 0) \
    X(tailwave, 141, 0) X(breath_in, 73, 0) X(breath, 67, 0) X(breath_r, 67, 0) X(pant, 61, 1) X(sink, 41, 0) X(sweep, 97, 0) X(caught, 61, 1) X(tear, 35, 0) \
    X(stars, 101, 0) X(swim_tired, 61, 1) X(rise, 61, 0) X(look, 121, 1) X(roar, 76, 0) X(flinch, 27, 0) X(crack, 61, 1) \
    X(hit_ice1, 11, 0) X(hit_ice2, 11, 0) X(hit_ice3, 11, 0) X(hit_caught1, 11, 0) X(hit_caught2, 11, 0) X(hit_pant1, 11, 0) X(hit_pant2, 11, 0) \
    X(free_caught, 35, 0) X(free_pant, 37, 0) X(burst_caught, 79, 0) X(death_pant, 25, 0) X(breath_in_r, 73, 0) X(breath_out, 19, 0) X(breath_out_r, 19, 0) X(cower, 35, 0) X(caught_down, CAUGHT_DOWN_N, 0)
#define AS_ENUM(n, f, l) C_##n,
#define AS_NAME(n, f, l) #n,
#define AS_LEN(n, f, l) f,
#define AS_LOOP(n, f, l) l,
enum { CLIPS(AS_ENUM) C_N };
static const char* const clip_name[] = {CLIPS(AS_NAME)};
static const u8 clip_len[] = {CLIPS(AS_LEN)};
static const u8 clip_loop[] = {CLIPS(AS_LOOP)};
enum { PT_GEM, PT_LAMP1, PT_LAMP2, PT_LAMP3, PT_HEAD, PT_SKULL };      /* ophion_body.h's points; PT_HEAD is the mouth */

enum { A_NONE, A_BREACH, A_LUNGE, A_SWEEP, A_TAIL, A_STARS, A_BREATH, A_DEMO, A_ENTER };
static const char* const attack_name[] = {"", "breach", "lunge", "sweep", "tail wave", "stars", "breath", "lantern scene", "entrance"};
typedef struct {
    u32 handle;
    f32 phi, clip_t, phase_t, cool_t, step_log;
    u32 clip, phase, hits, frozen, done, started, dying;
    u32 want_freeze, want_strike, lamps_armed, zones, still;
    f32 rr, spin, turned;                    /* the ring he swims on now; which way and how fast (1: as the clips); his yaw against the ring's */
    u32 warn, next, fleeing, corner, turn;   /* what the water boils for; the round's next attack; turn: how many attacks this round has seen */
    f32 warn_t, corner_t, bphi, hang_t, hit_t, card_t;
    u32 up; f32 ux, uz, uyaw, slide;         /* an attack from a place: which one; he stands at (ux, uz), facing uyaw */
    u32 bit, life, hits_on_link, back, zmask;
    f32 y, hide, dark_t, tired_t;            /* dark_t: round 3 without a lantern lit */
    f32 sx, sz, syaw, s_t;                   /* the slump: from here to the foot of the bank */
    u32 show_gem, show_lamps, dress, breath_side, lead_in; f32 demo_t;
    u32 awake, rest, on_dais, n, flash_up; f32 wait_t, ice_t, open_t, flash, flash_down, want_y;   /* awake: 0 the room is still, 1 his entrance, 2 the fight; rest: Link was in the water: no attack before he is back */
} Eel;
static Eel the_eel;      /* the mod's static memory is in full states as the actor's 256 bytes are, and he needs more than those */
static OphionBody body;                      /* ophion_body.h: the body follows the head */
static f32 seen[OB_POINTS][3]; static u32 seen_ok;   /* where his points are, from the bones (posed) */
static void spot_of(int p, f32 out[3]) { out[0] = seen[p][0]; out[1] = seen[p][1]; out[2] = seen[p][2]; }
static u32 registered;
/* Link's status word (play.mPlayerStatus[0][0]): while he aims an item, looks in first person or follows his thrown
 * boomerang, the game's own camera has the say (the boss camera would pull the aim off its target) */
WWHD_GAME_INFO_MEMBER(0x5CD8);
#define AIMING (0x1000u | 0x2000u | 0x4000u | 0x20000u | 0x80000u | 0x200000u | 0x400000u)
/* Link (play.mpPlayerPtr[0]) in R7, and no event (play.mEvtCtrl's running flag): R7 is loaded with R6 through the
 * boss door, so the serpent exists before Link comes in; the fight, its camera and music wait for him */
WWHD_GAME_INFO_MEMBER(0x5B34);
WWHD_GAME_INFO_MEMBER(0x51D0);
static int link_in_arena(void) {
    u32 play = (u32)wwhd_play_get(); if (!play) return 0;
    u32 link = *(volatile u32*)(play + WWHD_GAME_INFO_OFFSET(0x5B34));
    return link && *(volatile s8*)(link + 0x326) == ROOM;
}
static int event_running(void) {
    u32 play = (u32)wwhd_play_get();
    return play && *(volatile u8*)(play + WWHD_GAME_INFO_OFFSET(0x51D0) + 0xC2) != 0;
}
static int link_aiming(void) {
    u32 play = (u32)wwhd_play_get();
    return play && (*(volatile u32*)(play + WWHD_GAME_INFO_OFFSET(0x5CD8)) & AIMING) != 0;
}
static wwhd_actor_state_v1 st;
/* Link out on the water (on a floe or swimming in the ring): the serpent swims deep under him and doesn't breach.
 * walkB B3 (0.10.2) and r7y/r7z: its swimming body ran along the floe lines from three of the four jetties and Link,
 * running the floes to the dais, fell off beside it; a breach on the floe line threw him off too. */
static int link_xyz(f32 out[3]);
static f32 arctan2(f32 y, f32 x);
static f32 sqrt_f(f32 d2);
static f32 wrap(f32 a);
/* Link on the floes' water (not on a jetty or the dais): his angle round the ring from the head, or a big number */
static f32 link_water_angle(f32 phi, f32 out_r) {
    f32 lk[3];
    if (!link_xyz(lk) || lk[1] >= WATER_Y + 110.0f) return 99.0f;   /* the jetties' treads (up to +14.6), not the dais's step (+14.8) */
    {
        f32 dx = lk[0] - ARENA_X, dz = lk[2] - ARENA_Z, r = sqrt_f(dx * dx + dz * dz), d;
        if (r <= DAIS_R || r >= out_r) return 99.0f;
        d = wrap(phi - arctan2(dz, dx));
        return d < 0 ? -d : d;
    }
}
/* out on the water ring: on the floes or swimming, and in phases 1 and 3 on the jetties too (it swam over the floe
 * line before Link stepped onto it, pushing floes away: r7a2). In phase 2 its lamps must stay up for a lock from a
 * jetty, so only the floes and the water count. */
static int link_out(const Eel* e) { return link_water_angle(e->phi, e->phase == 2 ? FLOES_R : WATER_R) < 90.0f; }
static int link_xyz(f32 out[3]) {
    u32 play = (u32)wwhd_play_get(); if (!play) return 0;
    u32 link = *(volatile u32*)(play + WWHD_GAME_INFO_OFFSET(0x5B34));
    if (!link || *(volatile s8*)(link + 0x326) != ROOM) return 0;
    out[0] = *(volatile f32*)(link + 0x314); out[1] = *(volatile f32*)(link + 0x318); out[2] = *(volatile f32*)(link + 0x31C);
    return 1;
}

#include "ophion_sfx.h"

/* ---- maths (no libm) ---- */
static f32 wrap(f32 a) { while (a > PI) a -= 2 * PI; while (a < -PI) a += 2 * PI; return a; }
static f32 sine(f32 x) {
    x = wrap(x); f32 x2 = x * x;
    return x * (1.0f - x2 / 6.0f * (1.0f - x2 / 20.0f * (1.0f - x2 / 42.0f * (1.0f - x2 / 72.0f * (1.0f - x2 / 110.0f)))));
}
static f32 cosine(f32 x) { return sine(x + PI / 2); }
static f32 sqrt_f(f32 d2) {   /* Newton, enough for distances */
    f32 r = d2 > 1.0f ? d2 * 0.5f : 1.0f; int k;
    if (d2 <= 0) return 0;
    for (k = 0; k < 20; k++) r = 0.5f * (r + d2 / r);
    return r;
}
static f32 arctan2(f32 y, f32 x) {   /* within 0.005 rad */
    f32 ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, a, t;
    if (ax < 1e-6f && ay < 1e-6f) return 0;
    t = ax > ay ? ay / ax : ax / ay;
    a = t * (0.9998660f + t * t * (-0.3302995f + t * t * (0.1801410f + t * t * (-0.0851330f + t * t * 0.0208351f))));
    if (ay > ax) a = PI / 2 - a;
    if (x < 0) a = PI - a;
    return y < 0 ? -a : a;
}

/* ---- switches of R7 ---- */
static u32 save_info(void) { return WWHD_GAME_DATA(0x101F84DC, u32); }
static int sw_on(int sw) { u32 i = save_info(); return i && wwhd_dSv_info_c_isSwitch(i + 0x20, sw, ROOM) != 0; }
static u32 link_life(void) { u32 i = save_info(); return i ? *(volatile u16*)(i + 0x22) : 0; }
static void sw_set(int sw, int on) {
    u32 i = save_info(); if (!i) return;
    if (on) wwhd_dSv_info_c_onSwitch(i + 0x20, sw, ROOM); else wwhd_dSv_info_c_offSwitch(i + 0x20, sw, ROOM);
}

/* ---- R7's crystal switches by manifest id (mod.c's crystal step hook calls ophion_crystal_seen) ---- */
enum { LAMPS = 3, LANTERNS = 4 };
static u32 lamp_addr[LAMPS], lamp_id[LAMPS], gem_addr, gem_id, lan_addr[LANTERNS], lan_id[LANTERNS]; static f32 lan_t[LANTERNS];
static void note_crystal(u32 a) {
    static wwhd_stage_actor_tag_v1 t;
    if (wwhd_stage_actor_tag(a, &t) != 1 || t.room != ROOM) return;
    if (t.id[0] == 'l' && t.id[1] == 'a' && t.id[2] == 'm' && t.id[3] == 'p' && t.id[4] >= '1' && t.id[4] <= '3' && !t.id[5]) {
        int k = t.id[4] - '1';
        lamp_addr[k] = a; lamp_id[k] = *(volatile u32*)(a + 4);
    }
    if (t.id[0] == 'l' && t.id[1] == 'a' && t.id[2] == 'n' && t.id[3] == 't' && t.id[4] == 'e' && t.id[5] == 'r' && t.id[6] == 'n' && t.id[7] >= '1' && t.id[7] <= '4' && !t.id[8]) { int k = t.id[7] - '1'; lan_addr[k] = a; lan_id[k] = *(volatile u32*)(a + 4); }
    if (t.id[0] == 'g' && t.id[1] == 'e' && t.id[2] == 'm' && !t.id[3]) { gem_addr = a; gem_id = *(volatile u32*)(a + 4); }
}
void ophion_crystal_seen(u32 a) {
    int k;
    for (k = 0; k < LAMPS; k++) if (lamp_addr[k] == a && lamp_id[k] == *(volatile u32*)(a + 4)) return;
    if (gem_addr == a && gem_id == *(volatile u32*)(a + 4)) return;
    for (k = 0; k < LANTERNS; k++) if (lan_addr[k] == a && lan_id[k] == *(volatile u32*)(a + 4)) return;
    note_crystal(a);
}
static u32 gem(void) { return gem_addr && *(volatile u32*)(gem_addr + 4) == gem_id ? gem_addr : 0; }
static u32 lamp(int k) {   /* the live crystal, or 0 */
    u32 a = lamp_addr[k];
    return a && *(volatile u32*)(a + 4) == lamp_id[k] ? a : 0;
}
/* a crystal switch moved: its position, its model's matrix, its spheres (hit 65 up, as it makes them) */
#define SW_ONTIMER 0x74C
#define SW_CYL_C (0x4EC + 0x118)
#define SW_SPH_C (0x61C + 0x118)
static void wf(u32 a, f32 v) { *(volatile f32*)a = v; }
static void move_crystal(u32 a, f32 x, f32 y, f32 z) {
    if (!a) return;
    wf(a + 0x314, x); wf(a + 0x318, a == gem() ? ARENA_HIDE : y); wf(a + 0x31C, z);     /* the model has a gem of its own: the crystal is only the target, its picture stays under the floor */
    wwhd_daSwhit0_c__setDrawMtx((void*)a); wf(a + 0x318, y);
    wf(a + SW_CYL_C, x); wf(a + SW_CYL_C + 4, y); wf(a + SW_CYL_C + 8, z);
    wf(a + SW_SPH_C, x); wf(a + SW_SPH_C + 4, y + 65.0f); wf(a + SW_SPH_C + 8, z);
    wf(a + 0x37C, x); wf(a + 0x380, y + 65.0f); wf(a + 0x384, z);   /* eyePos */
    wf(a + 0x390, x); wf(a + 0x394, y + 65.0f); wf(a + 0x398, z);   /* attention_info.position: the lock-on */
}

/* ---- the serpent ---- */
static void log_i(const char* m, int v) { wwhd_log_int(m, v); }
static f32 yaw_rad(const Eel* e) { return e->up ? e->uyaw : wrap(PI - e->phi + e->turned); }
static f32 at_x(const Eel* e) { return e->up ? e->ux : ARENA_X + e->rr * cosine(e->phi); }
static f32 at_z(const Eel* e) { return e->up ? e->uz : ARENA_Z + e->rr * sine(e->phi); }
static void to_world(const Eel* e, f32 left, f32 height, f32 ahead, f32 out[3]) {   /* actor space -> world */
    f32 a = yaw_rad(e), s = sine(a), c = cosine(a);
    out[0] = at_x(e) + c * left + s * ahead; out[1] = e->y + height; out[2] = at_z(e) - s * left + c * ahead;
}
static u32 frame_of(const Eel* e) {
    u32 n = clip_len[e->clip], f = (u32)(e->clip_t * 30.0f + 0.01f);
    return clip_loop[e->clip] ? f % (n - 1) : (f < n ? f : n - 1u);
}
static int clip_over(const Eel* e) { return e->clip_t * 30.0f + 0.01f >= (f32)(clip_len[e->clip] - 1); }
static void place(Eel* e) {
    wwhd_vec p = {at_x(e), e->y, at_z(e)}; f32 yaw = yaw_rad(e), d = yaw * (180.0f / PI);
    wwhd_actor_set_position(e->handle, p.x, p.y, p.z);
    while (d >= 360.0f) d -= 360.0f; while (d < 0) d += 360.0f;
    wwhd_actor_set_rotation(e->handle, 0, d, 0);
    ophion_body_step(&body, e->handle, p, yaw, !e->up && !e->frozen && !e->dying && (e->clip == C_swim || e->clip == C_swim_tired));
}
static void play(Eel* e, u32 clip, f32 blend) {
    e->clip = clip; e->clip_t = 0;
    if (!wwhd_actor_play(e->handle, clip_name[clip], blend, 1.0f, 0, WWHD_PLAY_RESTART | (clip_loop[clip] ? WWHD_PLAY_LOOP : 0)) && rime_logging()) { wwhd_log("ophion: the clip was refused"); wwhd_log(clip_name[clip]); }
}
/* the weak point open (1) or shut (0): the body's hit zone (#775) and the brow gem's crystal switch ("gem", carried
 * on the gem each step) both report to the director; the crystal is the one the boomerang can lock on to */
static void zones(Eel* e, u32 mask) { if (mask != e->zones) { e->zones = mask; wwhd_actor_hit_zones(e->handle, mask); } }
/* his own blows: the bite (zone 2, before the head) and the chains (zones 3 to 6) */
#define Z_BITE 2u
#define Z_CHAINS 0x3Cu
static void bite(Eel* e, u32 mask, u32 damage) { if (mask != e->zmask) { e->zmask = mask; if (!wwhd_actor_attack_zones(e->handle, mask, damage) && mask) wwhd_log("ophion: the attack was refused"); } }
WWHD_GAME_FUNC(0x0259169C, void, game_hud_show, (void));      /* the hearts and buttons, as the game's own scenes put them away */
WWHD_GAME_FUNC(0x025916C4, void, game_hud_hide, (void));
enum { SHOT_END, SHOT_ENTER, SHOT_LANTERN };
static u32 test_push;      /* test option: strikes don't count, Link is put on another side of the gem before he breaks free */
static struct { u32 on, kind, skip; f32 t, len, fov, eye[3], at[3], go[3]; } C;   /* a round's end is staged: cine_start */
static Eel* live_eel; static unsigned long long crystal_hit_at;      /* the step in which a blow last met the gem's crystal */
/* mod.c's crystal hit (daSwhit0_c::checkHit): a hit on the gem crystal is the director's; the crystal stays off */
int ophion_gem_hit(u32 crystal, u32 attack_type) {
    Eel* e = live_eel;
    if (!crystal || crystal != gem()) return 0;
    if (!e || e->done || e->dying) return 1;
    if (rime_logging()) log_i("ophion: gem crystal hit, attack type", (int)attack_type);
    if ((attack_type & 0x40) && !e->frozen && rime_frost() && (e->zones & 1)) e->want_freeze = 1;
    if ((attack_type & 0x2) && e->frozen) { e->want_strike = 1; crystal_hit_at = wwhd_logic_step(); }
    return 1;
}
/* the crystals ride on him: the gem's; in round 2 the lamps' three, 1 floating on the surface over the hidden serpent, 2 on the lamps */
static void park_lamps(void) { int k; for (k = 0; k < LAMPS; k++) move_crystal(lamp(k), ARENA_X, 500.0f, ARENA_Z); }
/* for the test bot, which has no eyes: what a player sees him do, and the calm strip's middle (only with the log option on; home.pos of the
 * gem's crystal, which nobody reads) */
static void tell(const Eel* e);
/* a mod actor without lines asks to be "checked" (the A prompt) when Link is close: not him (as lw_fight.h's attention) */
static s32 own_same(u32 a, const f32* p) { return *(volatile s16*)(a + 8) == 0x7FFE && *(volatile f32*)(a + 0x314) == p[0] && *(volatile f32*)(a + 0x318) == p[1] && *(volatile f32*)(a + 0x31C) == p[2]; }
static u32 own_judge(u32 a, u32 p) { return own_same(a, (const f32*)p) ? a : 0; }
static int wave_from(f32 w[3]);
static f32 cam_w[3], lk_[3]; static unsigned long long cam_at;   /* the point the boss camera was given last, and when */
#define CAM_LOW 1600.0f      /* while Link stands on the dais: so the point between them stays above its top (1500) and its step; with 1520 it still touched the step (co1 to co6) */
static void no_check(wwhd_actor_handle h) {
    static wwhd_actor_state_v1 q; static f32 p[3]; static u32 at; q.size = sizeof q; q.version = 1; if (!wwhd_actor_get(h, &q)) return;
    p[0] = q.position.x; p[1] = q.position.y; p[2] = q.position.z; if (!at || !own_same(at, p)) at = wwhd_fopAcIt_Judge((u32)own_judge, (u32)p); if (!at) return;
    {   /* the target button: one target on him while he can be seen, where the danger comes from, so that the raised shield points there; none while he is under, in a
         * scene or dead. The lunge, the breath, the openings: the gem; the sweep: his neck, which stands still while the head swings; the tail wave: the place it comes from */
        Eel* e = &the_eel; u32 see = !C.on && !e->dying && !e->done && seen_ok && link_in_arena() && (e->up || e->frozen || e->clip == C_stars || e->clip == C_swim_tired || (e->clip == C_breach && frame_of(e) >= B_SURFACE && frame_of(e) < B_FALL)) && e->clip != C_sink && e->clip != C_snap && e->clip != C_slip; f32 w[3]; spot_of(PT_GEM, w);
        if (wave_from(w)) see = !C.on && !e->done && !e->dying && link_in_arena(); else if (e->clip == C_tailwave) { w[0] = at_x(e); w[2] = at_z(e); w[1] = 1640.0f; }
        else if (e->clip == C_sweep && frame_of(e) < S_CAUGHT + 4) { w[0] = at_x(e); w[2] = at_z(e); w[1] = 1680.0f; }
        /* the same place is where the boss camera looks (it is set in execute, this runs after it): while he is no target the camera's point stays. His gem deep under the
         * water drew the point the camera looks at into the dais's stone, and for one step it was pulled up to the stone from inside (rc2, round 3) */
        if (!see) { int i, fresh = wwhd_logic_step() - cam_at <= 1; for (i = 0; i < 3; ++i) if (fresh) w[i] = cam_w[i]; }
        if (!see && w[1] < CAM_LOW && link_xyz(lk_) && lk_[1] > WATER_Y + 90.0f) w[1] = CAM_LOW;
        *(volatile u32*)(at + 0x39C) = see ? 4 : 0; *(volatile u8*)(at + 0x38A) = 42;      /* the game's distance class 42: in the whole hall and on every side of Link (3, a common enemy's, gave nothing when he stood behind Link's back: zl1, zl2) */
        wf(at + 0x390, w[0]); wf(at + 0x394, w[1]); wf(at + 0x398, w[2]);
    }
}
static void posed(wwhd_actor_handle h, void* data) {
    no_check(h);
    Eel* e = &the_eel; (void)data; u32 i; int k;
    for (i = 0; i < OB_POINTS; ++i) if (!ophion_body_point(&body, h, i, seen[i])) return;
    seen_ok = 1; if (e->done) return; tell(e);
    if (e->show_gem) move_crystal(gem(), seen[PT_GEM][0], seen[PT_GEM][1] - 65.0f, seen[PT_GEM][2]);   /* the crystal's hit sphere (65 up) on the gem */
    else move_crystal(gem(), ARENA_X, 500.0f, ARENA_Z);
    if (e->phase != 2) return;
    if (!e->show_lamps) { park_lamps(); return; }
    for (k = 0; k < LAMPS; k++) { const f32* w = seen[PT_LAMP1 + k]; f32 low = WATER_Y + 4.0f; move_crystal(lamp(k), w[0], e->show_lamps == 2 || w[1] + 10.0f > low ? w[1] + 10.0f : low, w[2]); }
}
static void floe_by(const f32 w[3], f32 toward_centre) {
    f32 dx = ARENA_X - w[0], dz = ARENA_Z - w[2], r = sqrt_f(dx * dx + dz * dz); if (r < 1) r = 1;
    rime_relay_floe(w[0] + dx / r * toward_centre, WATER_Y, w[2] + dz / r * toward_centre, ROOM);
}
static int quarter(const Eel* e) {   /* 0..3: the quarter of the ring the serpent is in (lantern k at 45 + 90k deg) */
    f32 d = e->phi * (180.0f / PI); while (d < 0) d += 360.0f; while (d >= 360.0f) d -= 360.0f;
    return (int)(d / 90.0f);
}
WWHD_GAME_INFO_MEMBER(0x599C);
WWHD_GAME_FUNC(0x025CB374, s32, start_shock, (u32 vibration, s32 strength, s32 flags, void* dir));      /* dVibration_c::StartShock: the camera's shake */
static void shake(int strength) { static f32 up[3] = {0, 1, 0}; u32 play = (u32)wwhd_play_get(); if (play) start_shock(play + WWHD_GAME_INFO_OFFSET(0x599C), strength, -0x21, up); }
static void hit_stop(int frames) { WWHD_GAME_DATA(0x101EACB7, u8) = (u8)frames; }                      /* dScnPly_ply_c::setPauseTimer, as the game's bosses */
static void next_attack(Eel* e);
static void spot_of(int p, f32 out[3]);
#include "ophion_mood.h"
#include "ophion_look.h"
#include "ophion_sounds.h"
#include "ophion_send.h"
/* while the tail's wave runs: where it rose, in Link's own line (the wave's front is straight) */
static int wave_from(f32 w[3]) {
    f32 lk[3], s; if (!fx.magic || !fx.wave || !link_xyz(lk)) return 0; s = (lk[0] - fx.ix) * fx.uz - (lk[2] - fx.iz) * fx.ux;
    w[0] = fx.ix + fx.uz * s; w[1] = 1560.0f; w[2] = fx.iz - fx.ux * s; return 1;
}
static u32 shown_q; static f32 shown_t;
#include "ophion_light.h"
/* he freezes (his own state: the port's freeze would refuse the flinches): `hold` in the pose he is in (caught by the chain, out of breath),
 * else he lies in the ice along the ring, `sink` deep */
static void freeze(Eel* e, f32 seconds, u32 hold, f32 sink, u32 from_air) {
    f32 w[3]; spot_of(PT_GEM, w); e->frozen = hold ? 2 : 1; e->ice_t = seconds; e->open_t = 0; e->n = 0; bite(e, 0, 0); shake(3); e->tired_t = 0; e->warn = 0; e->want_strike = 0; snd(EV_FREEZE, w);
    if (hold) wwhd_actor_play_speed(e->handle, 0);
    else { e->up = 0; e->want_y = WATER_Y - sink; play(e, from_air ? C_freeze : C_frozen, from_air ? 0.15f : 0.3f); }
    dress(e, e->phase, 1); place(e); om_stun(1);
}
static void thaw(Eel* e, u32 then_clip) {
    u32 cornered = e->corner; e->cool_t = 0; e->warn = 0; e->corner = 0; dress(e, e->phase, 0); om_stun(0);
    if (e->frozen == 2) {   /* he was frozen where he stood: he tears himself away and is under */
        e->frozen = 0; play(e, e->up == A_SWEEP ? C_free_caught : C_free_pant, 0.1f); return;
    }
    if (e->phase == 1 || (e->phase == 3 && !cornered)) next_attack(e);      /* a freeze ended this one: the round's order goes on (in round 3 it didn't, and who froze him in every lunge never saw the stars and the breath) */
    e->frozen = 0; play(e, then_clip, 0.1f);
}
/* ---- a round's end is staged: the game's camera stands still (dCamera_c::Stop) while this one looks at him from across the dais, low, as the
 * gold breaks off; Link stands where he is (his input is held back) and nothing attacks meanwhile ---- */
/* a mod has one input filter: lampwarden.c's calls this */
void ophion_pad(wwhd_input_state* i) { if (C.on) { if (i->buttons & 0xC00Cu) C.skip = 1; i->buttons = 0; i->lx = i->ly = i->rx = i->ry = 0; } }
static void cine_end(void) { if (C.on) { void* b = wwhd_dCam_getBody(); C.on = 0; game_hud_show(); if (b) wwhd_dCamera_c__Start(b); wwhd_log("ophion: the camera is the game's again"); } }
static void cine_shot(u32 kind, f32 len, const f32 eye[3], const f32 at[3], const f32 go[3]) {
    int i; if (event_running()) return; C.kind = kind; C.t = 0; C.len = len; C.skip = 0; for (i = 0; i < 3; ++i) { C.eye[i] = eye[i]; C.at[i] = at[i]; C.go[i] = go[i]; }
    C.fov = kind == SHOT_LANTERN ? 52.0f : 50.0f; if (!C.on) { C.on = 1; game_hud_hide(); wwhd_dCamera_c__Stop(wwhd_dCam_getBody()); } wwhd_log("ophion: a scene is staged"); log_i("  kind", (int)kind);
}
/* In a staged scene Link stands on the dais, out of his way, turned to him: the cut to the scene's camera hides the step. Of 16 places the one that
 * is clear of him, of the camera and of the chest's place, and if it can be in the picture, beside the middle. */
static u32 link_actor(void) { u32 play = (u32)wwhd_play_get(); return play ? *(volatile u32*)(play + WWHD_GAME_INFO_OFFSET(0x5B34)) : 0; }
static void link_put(u32 l, const f32 p[3], s16 a) {      /* as daPy_lk_c::setPlayerPosAndAngle, which works in events only, and the port's test warp */
    int i; for (i = 0; i < 3; ++i) { wf(l + 0x314 + 4 * (u32)i, p[i]); wf(l + 0x300 + 4 * (u32)i, p[i]); }
    *(volatile s16*)(l + 0x322) = a; *(volatile s16*)(l + 0x32A) = a; *(volatile s16*)(l + 0x6926) = a;
    for (i = 0; i < 3; ++i) wf(0x1046CD48 + 4 * (u32)i, p[i]);      /* the HD game keeps his place once more and puts it back in every update (0240D130, setDebugKeep) */
    *(volatile s16*)0x1046CD12 = a; *(volatile s16*)0x1046CD0A = a;
}
static f32 put_at[3]; static s16 put_turn; static u32 put_n;      /* a swing's steps are taken from his feet's last places: they would pull him back, so he is put there again until he stays */
static void stage_link(const Eel* e, const f32 eye[3], const f32 look[3]) {
    u32 play = (u32)wwhd_play_get(), l = play ? *(volatile u32*)(play + WWHD_GAME_INFO_OFFSET(0x5B34)) : 0, i, best = 99; f32 lk[3], p[3], top = -1, hx = C.kind == SHOT_END ? seen[PT_GEM][0] : at_x(e), hz = C.kind == SHOT_END ? seen[PT_GEM][2] : at_z(e), snout = wrap(arctan2(seen[PT_HEAD][2] - eye[2], seen[PT_HEAD][0] - eye[0]) - arctan2(seen[PT_SKULL][2] - eye[2], seen[PT_SKULL][0] - eye[0])), sight = arctan2(look[2] - eye[2], look[0] - eye[0]);
    if (!l || !C.on || !link_xyz(lk)) return;
    for (i = 0; i < 16; ++i) {
        f32 a = (f32)i * (PI / 8.0f), x = ARENA_X + 190.0f * cosine(a), z = ARENA_Z + 190.0f * sine(a), near = 1e9f, d, off, v, sg; int k;
        for (k = 0; k < 2; ++k) { const f32* q = seen[k ? PT_HEAD : PT_GEM]; d = sqrt_f((q[0] - x) * (q[0] - x) + (q[2] - z) * (q[2] - z)); if (d < near) near = d; }
        d = sqrt_f((hx - x) * (hx - x) + (hz - z) * (hz - z)); if (d < near) near = d;
        d = sqrt_f((-2376.0f - x) * (-2376.0f - x) + (-5477.0f - z) * (-5477.0f - z)); if (near < 230.0f || d < 120.0f) continue;
        d = sqrt_f((eye[0] - x) * (eye[0] - x) + (eye[2] - z) * (eye[2] - z)); sg = off = wrap(arctan2(z - eye[2], x - eye[0]) - sight); if (off < 0) off = -off;
        if (C.kind == SHOT_LANTERN) { if (off < 1.0f) continue; v = near > 600.0f ? 0.6f : near / 1000.0f; }      /* the lantern's scene is about the light: Link out of the picture */
        else { if (d < 230.0f || off < 0.40f) continue; v = (off < 0.60f ? 1.0f : 0) + (sg * snout > 0 ? 0.5f : 0) + (d > 400.0f ? 0.4f : d / 1000.0f); }      /* at the picture's edge, before his snout, not before his body */
        if (v > top) { top = v; best = i; }
    }
    if (best == 99) { wwhd_log("ophion: no place for Link in the scene"); return; }
    p[0] = ARENA_X + 190.0f * cosine((f32)best * (PI / 8.0f)); p[1] = 1500.0f; p[2] = ARENA_Z + 190.0f * sine((f32)best * (PI / 8.0f));
    put_turn = (s16)(s32)(arctan2(hx - p[0], hz - p[2]) * (32768.0f / PI)); put_at[0] = p[0]; put_at[1] = p[1]; put_at[2] = p[2]; put_n = 1; link_put(l, p, put_turn); log_i("ophion: Link is staged on the dais, place", (int)best);
}
static void cine_start(const Eel* e, f32 len) {   /* a round's end: across the dais, low */
    f32 c = cosine(e->phi), n = sine(e->phi), lk[3], side = 170.0f, eye[3], at[3], go[3] = {c * 1.1f, 0.5f, n * 1.1f};
    if (link_xyz(lk)) { f32 x = ARENA_X - 250.0f * c - side * n, z = ARENA_Z - 250.0f * n + side * c; if (sqrt_f((lk[0] - x) * (lk[0] - x) + (lk[2] - z) * (lk[2] - z)) < 220.0f) side = -side; }
    eye[0] = ARENA_X - 250.0f * c - side * n; eye[1] = 1580.0f; eye[2] = ARENA_Z - 250.0f * n + side * c; spot_of(PT_GEM, at); at[1] += 60.0f; cine_shot(SHOT_END, len, eye, at, go); stage_link(e, eye, at);
}
static f32 cine_look[3];      /* what the entrance and the lantern scene look at */
static void cine_step(f32 dt) {
    u32 b = (u32)wwhd_dCam_getBody(); int i; if (!C.on) return; C.t += dt; if (!b || C.t > C.len || event_running()) { put_n = 0; cine_end(); return; }
    if (put_n) {      /* the whole scene long: he drifted over the dais (zb1: 80 to 180 units) */
        f32 k[3]; u32 l = link_actor(), far; if (l && link_xyz(k)) { f32 x = k[0] - put_at[0], z = k[2] - put_at[2]; far = x * x + z * z > 1.0f || k[1] < put_at[1] - 12.0f; if (far) { if (rime_logging() && (put_n < 12 || put_n % 30 == 0)) { log_i("ophion: Link moved in the scene, x10", (int)(x * 10)); log_i("  z10", (int)(z * 10)); log_i("  time of him", (int)put_n); } link_put(l, put_at, put_turn); } }
        ++put_n;
    }
    for (i = 0; i < 3; ++i) { f32 w = C.kind == SHOT_END ? (seen[PT_GEM][i] + seen[PT_HEAD][i]) * 0.5f : cine_look[i]; C.at[i] += (w - C.at[i]) * 0.12f; C.eye[i] += C.go[i]; wf(b + 0x10 + 4 * (u32)i, C.at[i]); wf(b + 0x1C + 4 * (u32)i, C.eye[i]); }
    wf(b + 0x38, C.fov);
}
static void next_phase(Eel* e) {
    ++e->phase; e->hits = 0; e->phase_t = 0; e->cool_t = 0; e->turn = 0; e->dark_t = 0;
    log_i("ophion: phase", (int)e->phase); e->warn = 0; e->next = e->phase == 2 ? A_STARS : A_LUNGE;
    if (e->phase == 2) { om_phase2(); e->lamps_armed = 0; e->lead_in = 1; }
    if (e->phase == 3) { int k; park_lamps(); e->show_lamps = 0; e->lead_in = 2; om_phase3(); for (k = 0; k < LANTERNS; ++k) if (lan_addr[k]) rime_light(lan_addr[k], 0); }      /* a lantern lit before counts for nothing now: round 3 begins in the dark */
    if (e->phase == 4) {   /* the end */
        e->dying = 1; e->up = 0; play(e, C_death_thrash, 0.15f); om_victory(); { f32 w[3]; spot_of(PT_HEAD, w); snd(EV_DEATH, w); } park_lamps(); e->y = WATER_Y; cine_start(e, 6.4f);
        wwhd_log("ophion: defeated");
    }
}


static void tell(const Eel* e) {
    u32 g = gem(), c = e->up, f = frame_of(e); if (!g || !rime_logging()) return;
    if (C.on) c = 99; else if (e->frozen) { c = 100; f = e->n; } else if (e->s_t > 0) c = 0; else if (e->clip == C_hang || e->clip == C_caught || e->clip == C_pant || (e->clip == C_sweep && f >= S_CAUGHT + 4)) c = 20;
    else if (fx.wave || e->clip == C_tailwave) c = A_TAIL; else if (fx_stars() || e->clip == C_stars) { c = A_STARS; f = fx_stars() ? 60 : f; } else if (e->clip == C_breath || e->clip == C_breath_r) f += 100;
    else if (e->clip == C_sink || e->clip == C_snap || e->clip == C_tear || e->clip == C_slip) c = 0;
    wf(g + 0x2EC, (f32)(c * 1000 + f)); wf(g + 0x2F0, ARENA_X + fx.uz * fx.s0); wf(g + 0x2F4, ARENA_Z - fx.ux * fx.s0);
}
/* Out of swimming time the game puts Link back inside the boss door and loads the room again: the fight goes on in its round with the
 * hits it had. Remembered while he swims; forgotten when he is seen in another room (he left, or Continue after a death) or is dead. */
static struct { u32 on, phase, hits; } kept;
static void keep_round(const Eel* e) {
    f32 lk[3]; if (e->done || e->dying || e->phase > 3) { kept.on = 0; return; }
    kept.on = link_xyz(lk) && lk[1] < WATER_Y + 12.0f && link_life() > 0; kept.phase = e->phase; kept.hits = e->hits;
}
static void create(wwhd_actor_handle h, void* data, u32 reason) {
    Eel* e = &the_eel; (void)data; e->handle = h;
    if (reason == WWHD_ACTOR_NEW) {
        u32 i; for (i = 0; i < sizeof(Eel); i++) ((u8*)e)[i] = 0;
        e->handle = h; e->phase = 1; e->rr = RING; e->spin = 1; e->hide = HIDE_DEPTH; e->y = WATER_Y - HIDE_DEPTH; e->zones = 0xFF; e->next = A_BREACH; e->dress = 99;
        e->done = (u32)sw_on(SW_HEART);
        e->phase = (u32)wwhd_config_int("boss_test_phase", 1);          /* test options */
        if (e->phase < 1 || e->phase > 3) e->phase = 1;
        if (kept.on && !e->done) { e->phase = kept.phase; e->hits = kept.hits; e->back = 1; log_i("ophion: Link was put back from the water: the round goes on, round", (int)e->phase); log_i("  hits", (int)e->hits); }
        kept.on = 0; if (e->phase > 1) e->next = e->phase == 2 ? A_STARS : A_LUNGE;
        e->still = (u32)wwhd_config_bool("boss_test_still", 0); test_push = (u32)wwhd_config_bool("boss_test_push", 0); rule_a = (u32)wwhd_config_bool("boss_test_rule_a", 0);
        e->phi = wrap((f32)wwhd_config_int("boss_test_angle", 0) * (PI / 180.0f));
        fx_stop();
    }
    if (reason == WWHD_ACTOR_NEW) { om_stop(0); G.learned = G.froze = 0; G.gem = 0; G.faint = 0; shown_q = 0; }
    cine_end(); seen_ok = 0; if (reason == WWHD_ACTOR_RESTORED && !e->done) flash_none(e); ophion_body_start(&body, h, reason == WWHD_ACTOR_RESTORED);
    wwhd_actor_set_collision(h, 150, 200, 0);   /* no body cylinder: the head's hit zone and the floes do the rest */
    wwhd_log(e->done ? "ophion: already defeated" : reason == WWHD_ACTOR_RESTORED ? "ophion: restored" : "ophion: new");
    if (e->done) { e->y = WATER_Y - 3000.0f; place(e); zones(e, 0); return; }
    if (reason == WWHD_ACTOR_RESTORED) return;
    wwhd_actor_hit_zones(h, 0); e->zones = 0; dress(e, e->phase, 0); play(e, C_swim, 0); place(e);
}
static void on_hit(wwhd_actor_handle h, void* data, const wwhd_actor_hit_v1* hit) {
    Eel* e = &the_eel; (void)data; (void)h;
    if (e->done || e->dying || hit->zone != 1) return;
    if (rime_logging()) { log_i("ophion: head hit, weapon", (int)hit->weapon); log_i("  attack type", (int)hit->attack_type); }
    if (hit->weapon == WWHD_WEAPON_BOOMERANG && !e->frozen && rime_frost() && (e->zones & 1)) e->want_freeze = 1;
    if (hit->weapon == WWHD_WEAPON_SWORD) { if (e->frozen) e->want_strike = 1; else { static unsigned long long last; unsigned long long now = wwhd_logic_step(); if (now - last > 8) { last = now; f32 w[3] = {hit->position.x, hit->position.y, hit->position.z}; blow(e, BLOW_NONE, w); } } }      /* on his gold and skin it does nothing */
}

/* ---- R3's light: the lanterns that burn; he stays out of their quarters ---- */
static int burns(int q) { return sw_on(SW_LANTERN0 + (q & 3)); }
static int quarter_of(f32 phi) { f32 d = wrap(phi) * (180.0f / PI); if (d < 0) d += 360.0f; return (int)(d / 90.0f) & 3; }
/* the player's own lights */
static int burning(void) { int k, n = 0; for (k = 0; k < LANTERNS; k++) n += burns(k); return n; }
/* round 3: a lantern burns LANTERN_S, longer than the item's lock (20 s), because his attacks come in between; and none goes out while three
 * have him cornered (actionOnTimer turns the crystal off when its timer is down) */
static void lanterns_burn(const Eel* e, f32 dt) {
    int k, all = burning() >= 3 || e->corner; if (e->phase != 3) return;
    for (k = 0; k < LANTERNS; k++) {
        u32 a = lan_addr[k]; if (!a || *(volatile u32*)(a + 4) != lan_id[k]) continue;
        if (!burns(k)) { lan_t[k] = 0; continue; }
        if ((lan_t[k] += dt) < LANTERN_S || all) if (*(volatile u16*)(a + SW_ONTIMER) < 3) *(volatile s16*)(a + SW_ONTIMER) = 3;
    }
}
static int dark_quarter(const Eel* e) { int k, q = quarter_of(e->phi); if (!burns(q)) return q; for (k = 1; k <= 2; k++) { if (!burns(q - k)) return (q - k) & 3; if (!burns(q + k)) return (q + k) & 3; } return q; }
static void swim_on(Eel* e, f32 dt) {
    f32 v = SPEED / RING, want = e->spin < 0 ? -1.0f : 1.0f, k;
    if (e->clip == C_swim_tired || e->clip == C_stars) v *= 0.35f;
    if (e->phase == 3) {
        int q = quarter_of(e->phi);
        if (burns(q) && burning() < LANTERNS) {   /* a light came on over him: he flees to the dark; with all four lit there is none: he is cornered where he is (he fled for good, and none of the four ever went out) */
            int d = dark_quarter(e); f32 mid = ((f32)d * 90.0f + 45.0f) * (PI / 180.0f), a = wrap(mid - e->phi);
            if (!e->fleeing) { e->fleeing = 1; log_i("ophion: he shies from the light, quarter", q); { f32 w[3] = {at_x(e), WATER_Y, at_z(e)}; snd(EV_SHY, w); } splash_at(e, 1.6f); }
            want = a > 0 ? -1.0f : 1.0f; v *= 2.4f;
        } else {
            e->fleeing = 0;
            if (burns(quarter_of(e->phi - e->spin * 0.30f))) { want = e->spin > 0 ? -1.0f : 1.0f; }
        }
    } else want = 1.0f;
    k = dt * (e->fleeing ? 5.0f : 3.0f); e->spin += want > e->spin ? (want - e->spin < k ? want - e->spin : k) : (e->spin - want < k ? want - e->spin : -k);
    { f32 t = want > 0 ? 0 : PI, d = wrap(t - e->turned), m = 4.0f * dt; e->turned = wrap(e->turned + (d > m ? m : d < -m ? -m : d)); }
    e->phi = wrap(e->phi - e->spin * v * dt);
    e->rr += (RING - e->rr) * (dt * 1.5f > 1 ? 1 : dt * 1.5f);
}

/* ---- where he comes up ---- */
/* to strike at Link: on the dais from his own side of it, on the floor from the ring's bank before Link. The others: at a fixed distance
 * from the middle, facing it, and only while Link is on the dais. out: angle, distance from the middle, 1 on the outer floor */
static int attack_place(Eel* e, u32 what, f32 out[3]) {
    f32 lk[3], dx, dz, rl, tl, a, r;
    if (!link_xyz(lk) || lk[1] < WATER_Y + 110.0f) return 0;
    dx = lk[0] - ARENA_X; dz = lk[2] - ARENA_Z; rl = sqrt_f(dx * dx + dz * dz); tl = arctan2(dz, dx); out[2] = rl <= DAIS_R ? 0.0f : 1.0f;
    if (rl > DAIS_R && rl < WATER_R) return 0;
    if (what == A_STARS) { out[0] = e->phi; out[1] = RING; return 1; }
    if (what == A_LUNGE) {
        if (rl <= DAIS_R) {
            f32 off, along; a = e->phi; off = rl * sine(wrap(tl - a)); along = rl * cosine(wrap(tl - a));
            off = off < 0 ? -off : off; if (off > REACH - 10.0f) off = REACH - 10.0f;
            r = along + sqrt_f(REACH * REACH - off * off); if (r < 425.0f) r = 425.0f; if (r > 720.0f) r = 720.0f;
        } else { a = tl; r = rl - REACH; if (r > 1105.0f) r = 1105.0f; if (r < 800.0f) r = 800.0f; }
    } else {
        if (rl > DAIS_R) return 0;
        a = e->phi; r = what == A_SWEEP ? 450.0f : what == A_TAIL ? 640.0f : 540.0f;
        if (what == A_SWEEP && rl > 150.0f) a = wrap(tl + (wrap(e->phi - tl) > 0 ? 1.2f : -1.2f));   /* from his side, so that the free half is a step away */
        if (what == A_BREATH && burns(quarter_of(a))) a = ((f32)dark_quarter(e) * 90.0f + 45.0f) * (PI / 180.0f);
    }
    if (e->phase == 3 && burns(quarter_of(a))) return 0;      /* not out of the light */
    out[0] = a; out[1] = r; return 1;
}
static void set_up(Eel* e, u32 what, f32 a, f32 r) {
    f32 lk[3]; e->up = what; e->ux = ARENA_X + r * cosine(a); e->uz = ARENA_Z + r * sine(a); e->uyaw = arctan2(ARENA_X - e->ux, ARENA_Z - e->uz);
    if (what == A_LUNGE && link_xyz(lk)) e->uyaw = arctan2(lk[0] - e->ux, lk[2] - e->uz);
}
/* the rounds' rhythm: 1 breach, lunge, sweep; 2 stars, tail wave; 3 lunge, stars, and once a lantern burns the breath */
static void next_attack(Eel* e) {
    static const u8 r1[3] = {A_LUNGE, A_SWEEP, A_BREACH}, r3[3] = {A_STARS, A_BREATH, A_LUNGE};
    ++e->turn;
    if (e->phase == 1) e->next = r1[(e->turn - 1) % 3]; else if (e->phase == 2) e->next = e->turn & 1 ? A_TAIL : A_STARS;
    else { e->next = r3[(e->turn - 1) % 3]; if (e->next == A_BREATH && !burning()) e->next = A_LUNGE; }
}
static void down(Eel* e) {     /* under again, on his ring where he stood */
    e->phi = arctan2(e->uz - ARENA_Z, e->ux - ARENA_X); e->rr = sqrt_f((e->ux - ARENA_X) * (e->ux - ARENA_X) + (e->uz - ARENA_Z) * (e->uz - ARENA_Z));
    e->up = 0; e->hide = HIDE_DEPTH; e->y = WATER_Y - HIDE_DEPTH; bite(e, 0, 0); play(e, C_swim, 0.1f); e->cool_t = 0; next_attack(e); place(e);
}
static void rises(Eel* e, f32 size) {   /* the column; his name in the log with the step, for the test tools */
    f32 w[3]; to_world(e, 0, 0, -100.0f, w); w[1] = WATER_Y; ophfx_breach_of(&fx, e->handle, size); snd(EV_BURST, w);
    wwhd_log("ophion: he rises for the"); wwhd_log(attack_name[e->up]); log_i("  step", (int)wwhd_logic_step()); log_i("  x", (int)e->ux); log_i("  z", (int)e->uz);
}
static int called_off(Eel* e, const f32 lk[3], int here) { (void)lk; return link_out(e) || !here || event_running(); }
static void watch_hits(Eel* e, const f32 lk[3]) {
    u32 life = link_life();
    if (e->life && life < e->life) { ++e->hits_on_link; { u32 l = link_actor(); wwhd_actor_handle k = wwhd_actor_find("ophion_hit"); static wwhd_actor_state_v1 q; q.size = sizeof q; q.version = 1; if (rime_logging() && l && k && wwhd_actor_get(k, &q)) { f32 sh = (f32)*(volatile s16*)(l + 0x6996) * (PI / 32768.0f); log_i("ophion: hit: shield front against the danger's actor, degrees", (int)(57.3f * wrap(arctan2(q.position.x - lk[0], q.position.z - lk[2]) - sh))); log_i("  against his own actor", (int)(57.3f * wrap(arctan2(at_x(e) - lk[0], at_z(e) - lk[2]) - sh))); log_i("  against the gem", (int)(57.3f * wrap(arctan2(seen[PT_GEM][0] - lk[0], seen[PT_GEM][2] - lk[2]) - sh))); log_i("  danger", (int)fx_hurts); log_i("  Link's flags", (int)*(volatile u32*)(l + 0x3A8)); } }
        wwhd_log("ophion: Link is hit in the attack"); wwhd_log(attack_name[e->up ? e->up : A_STARS]); log_i("  quarter hearts", (int)(e->life - life)); log_i("  frame", (int)frame_of(e)); log_i("  link r", (int)sqrt_f((lk[0] - ARENA_X) * (lk[0] - ARENA_X) + (lk[2] - ARENA_Z) * (lk[2] - ARENA_Z))); e->hit_t = 0; }
    e->life = life;
}
/* he hangs on the stone, to be frozen: in round 1, and in round 3 once a lantern burns */
static int lunge_opens(const Eel* e) { return e->phase == 1 || (e->phase == 3 && burning() > 0); }
static void lunge_step(Eel* e, f32 dt, const f32 lk[3], int here) {
    u32 f = frame_of(e);
    if (e->clip == C_lunge) {
        if (f < L_LOCK && here) {   /* he turns after Link, at most 170 degrees a second */
            f32 want = arctan2(lk[0] - e->ux, lk[2] - e->uz), d = wrap(want - e->uyaw), m = 3.0f * dt; e->uyaw = wrap(e->uyaw + (d > m ? m : d < -m ? -m : d));
        }
        if (f >= L_WIND && e->bit == 1) { e->bit = 2; snd_head(EV_WINDUP); }
        if (f >= L_LOCK && e->bit == 2) {
            e->bit = 3;
            if (called_off(e, lk, here)) { wwhd_log("ophion: the lunge: Link is off the stone, he lets it be"); play(e, C_snap, 0.15f); e->bit = 9; return; }
            { f32 dx = lk[0] - e->ux, dz = lk[2] - e->uz; e->slide = sqrt_f(dx * dx + dz * dz) - REACH; if (e->slide > 130.0f) e->slide = 130.0f; if (e->slide < -70.0f) e->slide = -70.0f; }
        }
        if (f >= L_STRIKE && e->bit == 3) { e->bit = 4; snd_head(EV_STRIKE); bite(e, Z_BITE, 4); wwhd_log("ophion: the lunge: he strikes"); log_i("  step", (int)wwhd_logic_step()); log_i("  link x", (int)lk[0]); log_i("  link z", (int)lk[2]); }
        if (f >= L_STRIKE && f < L_DOWN) {   /* the whole neck comes with it, but he stays in the water */
            f32 k = e->slide * dt * 30.0f / (f32)(L_DOWN - L_STRIKE), x = e->ux + k * sine(e->uyaw), z = e->uz + k * cosine(e->uyaw), rx = x - ARENA_X, rz = z - ARENA_Z, rr = sqrt_f(rx * rx + rz * rz);
            if (rr > 420.0f && rr < 1120.0f) { e->ux = x; e->uz = z; }
        }
        if (f >= L_DOWN + 4 && e->bit == 4) { e->bit = 5; bite(e, 0, 0); }
        if (f >= L_DOWN && e->slide < 900.0f) { f32 w[3]; e->slide = 999.0f; shake(4); spot_of(PT_HEAD, w); snd(EV_SLAM, w); ophfx_ring(&fx, w[0], w[2], 0.7f); }
        if (!lunge_opens(e) && f >= L_DOWN + 4) { bite(e, 0, 0); play(e, C_snap, 0.1f); return; }      /* no invitation */
        if (clip_over(e)) { bite(e, 0, 0); if (lunge_opens(e)) { play(e, C_hang, 0.15f); e->hang_t = 0; } else play(e, C_snap, 0.1f); }
    } else if (e->clip == C_hang) { if ((e->hang_t += dt) >= HANG_S) play(e, C_slip, 0.1f); }
    else if ((e->clip == C_snap || e->clip == C_slip) && clip_over(e)) { down(e); return; }
    zones(e, lunge_opens(e) && (e->clip == C_hang || (e->clip == C_lunge && f >= L_DOWN + 2)));
}
static void chain_sparks(const Eel* e, const short c[2][3], u32 n, f32 up) { f32 w[3]; to_world(e, c[1][0], c[1][1], c[1][2], w); ophfx_sparks(&fx, w, n, up); }
#define PULL1 11              /* the clip caught: he pulls at the chain */
#define PULL2 40
/* the gem glints when it can be hit: slowly while the Boomerang can freeze him there, fast and with sparks while it can be struck */
static void gem_glint(Eel* e, f32 dt) {
    static f32 t, sp; static u32 on; u32 k = e->frozen ? 2u : (e->zones & 1) && (e->clip == C_breach || e->clip == C_sweep || e->clip == C_caught || e->clip == C_hang || e->clip == C_pant) ? 1u : 0; f32 w[3];
    if (C.on || e->dying || e->done || e->flash > 0) k = 0; if (!k) { if (on && !(e->flash > 0) && !e->dying) wwhd_actor_material_glow(e->handle, "gem", 0.95f); on = 0; t = sp = 0; return; }
    on = k; t += dt; wwhd_actor_material_glow(e->handle, "gem", 0.95f + (k == 2 ? 1.3f : 0.8f) * (0.5f - 0.5f * cosine(t * (k == 2 ? 14.0f : 7.0f))));
    if (k == 2 && (sp -= dt) <= 0) { sp = 0.7f; spot_of(PT_GEM, w); ophfx_sparks(&fx, w, 4, 7.0f); }
}
static void sweep_step(Eel* e, f32 dt, const f32 lk[3], int here) {
    u32 f = frame_of(e);
    if (e->clip == C_sweep) {
        if (f >= 16 && e->bit == 1) { e->bit = 2; snd_head(EV_RATTLE); if (called_off(e, lk, here)) { play(e, C_sink, 0.3f); return; } }
        if (f >= S_SWING && e->bit == 2) { e->bit = 3; if (called_off(e, lk, here)) { play(e, C_sink, 0.3f); return; } snd_head(EV_SWING); bite(e, Z_CHAINS, 2); wwhd_log("ophion: the chains swing"); log_i("  step", (int)wwhd_logic_step()); }
        if (f >= S_CAUGHT && e->bit == 3) { e->bit = 4; bite(e, 0, 0); shake(6); hit_stop(3); snd_head(EV_CAUGHT); snd_head(EV_HURT); wwhd_log("ophion: a chain is caught on the edge"); }
        if (f == 73) chain_sparks(e, ophion_sweep_chains[f], 10, 13); if (f == 76 || f == 79) chain_sparks(e, ophion_sweep_chains[f], 4, 9);
        if (clip_over(e)) { play(e, C_caught, 0.3f); e->hang_t = 0; }
    } else if (e->clip == C_caught) { { static u32 was; if (f != was && (f == PULL1 || f == PULL2)) { snd_head(EV_CAUGHT); shake(2); chain_sparks(e, ophion_caught_chains[f], 8, 11); } was = f; } if ((e->hang_t += dt) >= CAUGHT_S) { play(e, C_tear, 0.1f); snd_head(EV_RATTLE); } }
    else { if (e->clip == C_tear && f == 10) chain_sparks(e, ophion_tear_chains[f], 10, 13); if (clip_over(e)) { down(e); return; } }
    zones(e, (e->clip == C_sweep && f >= S_CAUGHT + 4) || e->clip == C_caught);
}
static void tail_step(Eel* e, const f32 lk[3], int here) {
    u32 f = frame_of(e);
    if (e->clip == C_tailwave) {
        if (f >= 20 && e->bit == 1) { e->bit = 2; if (called_off(e, lk, here)) { play(e, C_sink, 0.3f); return; } { f32 w[3]; to_world(e, T_LEFT, 0, 0, w); ophfx_lines(&fx, w, lk); } snd_head(EV_WINDUP); }
        if (f >= 46 && e->bit == 2) { e->bit = 3; }
        if (f >= T_IMPACT && e->bit == 3) { f32 w[3]; e->bit = 4; spot_of(PT_HEAD, w); to_world(e, T_LEFT, 0, 0, w); w[1] = WATER_Y; wwhd_ky_water_pillar(w, 2.4f, 1.4f, 0); ophfx_ring(&fx, w[0], w[2], 1.6f); snd(EV_BURST, w); snd(EV_WAVE, w); shake(6); ophfx_wave(&fx); wwhd_log("ophion: the tail strikes the water"); log_i("  step", (int)wwhd_logic_step()); }
    }
    if (clip_over(e)) { down(e); return; }
    zones(e, 0);
}
static void breath_step(Eel* e, f32 dt, const f32 lk[3], int here) {
    u32 f = frame_of(e);
    if (e->clip == C_breath_in || e->clip == C_breath_in_r) {
        if (f >= 18 && e->bit == 1) { e->bit = 2; }
        if (f >= 18 && f < 66) { f32 w[3]; spot_of(PT_HEAD, w); snd_on(EV_INHALE, w); }
        if (f == 22 || f == 44) wwhd_actor_material_texture(e->handle, "mouth", f == 22 ? "mouth-cold1" : "mouth-cold2");
        if (clip_over(e)) {
            if (called_off(e, lk, here)) { wwhd_actor_material_texture(e->handle, "mouth", 0); play(e, C_sink, 0.2f); return; }
            play(e, e->breath_side ? C_breath_r : C_breath, 0.1f); e->bit = 3;
        }
    } else if (e->clip == C_breath || e->clip == C_breath_r) {
        if (f >= 6 && e->bit == 3) { e->bit = 4; wwhd_log("ophion: the breath"); log_i("  step", (int)wwhd_logic_step()); log_i("  to his left", e->clip == C_breath_r); }
        if (f >= 6 && f <= 58) { f32 w[3]; spot_of(PT_HEAD, w); snd_on(EV_BREATH, w); }
        if (f >= 6 && f <= 58 && (f & 1) == 0) { const short (*t)[2][3] = e->clip == C_breath ? ophion_breath_mouth : ophion_breath_r_mouth; f32 m[3], d[3]; to_world(e, t[f][0][0], t[f][0][1], t[f][0][2], m); to_world(e, t[f][1][0], t[f][1][1], t[f][1][2], d); d[0] = (d[0] - at_x(e)) / 1000.0f; d[1] = (d[1] - e->y) / 1000.0f; d[2] = (d[2] - at_z(e)) / 1000.0f; ophfx_jet(&fx, m, d); }
        if (clip_over(e)) { wwhd_actor_material_texture(e->handle, "mouth", 0); play(e, e->clip == C_breath ? C_breath_out : C_breath_out_r, 0.1f); }
    } else if (e->clip == C_breath_out || e->clip == C_breath_out_r) { if (clip_over(e)) { play(e, C_pant, 0.15f); e->hang_t = 0; }
    } else if (e->clip == C_pant) { if ((e->hang_t += dt) >= PANT_S) play(e, C_sink, 0.25f); }
    else if (clip_over(e)) { down(e); return; }
    zones(e, e->clip == C_pant || ((e->clip == C_breath_out || e->clip == C_breath_out_r) && f > 8));
}
/* ---- his entrance: Link has reached the dais. 0 the water boils, 2.0 he breaks through, 4.0 he looks for Link, 5.5 he draws breath and roars
 * (the name card at 6.0), 8.0 he lets himself down, 9.4 the fight ---- */
static u32 entered_before;
#define HINT_S 45.0f
#define ENTER_R 490.0f        /* close before the dais: his head stands over its edge */
static void enter_start(Eel* e) {
    f32 lk[3], a, eye[3], at[3], go[3], c, n; if (!link_xyz(lk)) return; a = arctan2(lk[2] - ARENA_Z, lk[0] - ARENA_X) + PI; c = cosine(a); n = sine(a);
    e->awake = 1; e->phi = wrap(a); e->rr = ENTER_R; set_warn(a, ENTER_R); e->warn_t = 0; e->bit = 0;
    eye[0] = ARENA_X - c * 300.0f - n * 190.0f; eye[1] = 1500.0f + 150.0f; eye[2] = ARENA_Z - n * 300.0f + c * 190.0f; at[0] = M.at[0]; at[1] = WATER_Y + 130.0f; at[2] = M.at[2]; go[0] = -n * 0.35f; go[1] = -0.1f; go[2] = c * 0.35f;
    cine_look[0] = at[0]; cine_look[1] = at[1]; cine_look[2] = at[2]; cine_shot(SHOT_ENTER, 9.4f, eye, at, go); om_entrance(); snd(EV_BOIL, M.at); wwhd_log("ophion: the entrance"); log_i("  step", (int)wwhd_logic_step());
}
static void enter_step(Eel* e, f32 dt) {
    f32 w[3]; e->wait_t += dt;
    if (!C.on || (C.skip && entered_before)) {      /* over, or skipped (from the second time on) */
        int cut = C.on; e->awake = 2; entered_before = 1; e->warn = 0; e->next = A_BREACH; if (cut) { cine_end(); om_start(); }
        e->card_t = e->card_t > 0 ? e->card_t : 9.0f; e->rr = RING; if (e->up) { e->next = A_BREACH; e->ux = ARENA_X + e->rr * cosine(e->phi); e->uz = ARENA_Z + e->rr * sine(e->phi); } e->up = 0; e->hide = HIDE_DEPTH; e->y = WATER_Y - HIDE_DEPTH; play(e, C_swim, 0.1f); e->cool_t = 0; place(e);
        wwhd_log("ophion: the fight begins"); return;
    }
    if (C.t < 2.0f) { e->warn = A_BREACH; e->warn_t = C.t; if (e->bit == 0) e->bit = 1; place(e); return; }
    if (!e->up) { e->warn = 0; e->bit = 1; set_up(e, A_ENTER, e->phi, ENTER_R); e->y = WATER_Y; play(e, C_rise, 0); e->slide = 0; }
    if (e->clip == C_rise && !(e->slide > 0) && frame_of(e) >= 12) { e->slide = 1; if (!ophfx_exit(e->handle, w)) { w[0] = e->ux; w[2] = e->uz; } w[1] = WATER_Y; wwhd_ky_water_pillar(w, 2.0f, 1.2f, 0); ophfx_breach_of(&fx, e->handle, 1.4f); snd(EV_BURST, w); shake(7); }
    if (e->clip == C_rise && clip_over(e)) play(e, C_look, 0.15f);
    if (C.t >= 4.6f && e->bit == 1 && C.fov > 49.0f) {      /* from low behind Link's shoulder: how big he is */
        f32 lk[3], c, n, d;      /* far behind Link with a long lens: Link keeps his size, Ophion stands over him */
        if (link_xyz(lk)) {
            c = e->ux - lk[0]; n = e->uz - lk[2]; d = sqrt_f(c * c + n * n); if (d < 1) d = 1; c /= d; n /= d;
            C.eye[0] = lk[0] - c * 460.0f - n * 125.0f; C.eye[1] = lk[1] + 34.0f; C.eye[2] = lk[2] - n * 460.0f + c * 125.0f; C.go[0] = c * 0.3f; C.go[1] = 0; C.go[2] = n * 0.3f; C.fov = 33.0f;
            { u32 l = link_actor(); if (l) link_put(l, lk, (s16)(s32)(arctan2(c, n) * (32768.0f / PI))); }
            C.at[0] = cine_look[0] = e->ux; C.at[1] = cine_look[1] = lk[1] + 34.0f + 0.165f * (460.0f + d); C.at[2] = cine_look[2] = e->uz;
        }
    }
    if (C.t >= 5.5f && e->clip == C_look) { play(e, C_roar, 0.3f); }
    if (C.t >= 6.0f && e->bit == 1) { e->bit = 2; e->card_t = 0.01f; spot_of(PT_HEAD, w); snd(EV_ROAR, w); shake(5); }
    if (C.t >= 8.0f && e->clip == C_roar) play(e, C_sink, 0.15f);
    spot_of(PT_GEM, w); cine_look[0] = e->ux * 0.5f + w[0] * 0.5f; if (C.fov > 49.0f) cine_look[1] = w[1] - 60.0f; cine_look[2] = e->uz * 0.5f + w[2] * 0.5f; place(e);
}
/* ---- the lantern scene: cause and effect in one picture. He rises near a dark lantern, it lights up by itself, he shies from it and is gone; the
 * quarter stays light. After round 2, and again when DEMO_S long none burns ---- */
static int dark_q; static u32 demo_seen;      /* the lantern of the scene (+ 1): it shows what light does and goes out 3 s after the scene: the player's turn */
static void demo_start(Eel* e) {
    int q = quarter_of(e->phi); f32 a = ((f32)q * 90.0f + 45.0f) * (PI / 180.0f), b = a - 0.42f, eye[3], at[3], go[3], lk[3], L[3]; lantern_spot(q, L); set_up(e, A_DEMO, b, 900.0f); e->bit = (u32)q; e->y = WATER_Y; e->demo_t = 0.001f;
    e->uyaw = arctan2(L[0] - e->ux, L[2] - e->uz); play(e, C_rise, 0); wwhd_actor_play_speed(e->handle, 1.6f); e->dark_t = 0; e->warn = 0;
    eye[0] = ARENA_X + 150.0f * cosine(a + 1.5f); eye[1] = 1500.0f + 150.0f; eye[2] = ARENA_Z + 150.0f * sine(a + 1.5f);
    if (link_xyz(lk) && sqrt_f((lk[0] - eye[0]) * (lk[0] - eye[0]) + (lk[2] - eye[2]) * (lk[2] - eye[2])) < 230.0f) { eye[0] = ARENA_X - 120.0f * cosine(a); eye[2] = ARENA_Z - 120.0f * sine(a); eye[1] = 1500.0f + 250.0f; }
    cine_look[0] = at[0] = L[0] * 0.62f + e->ux * 0.38f; cine_look[1] = at[1] = 1590.0f; cine_look[2] = at[2] = L[2] * 0.62f + e->uz * 0.38f; go[0] = cosine(a) * 0.8f; go[1] = 0; go[2] = sine(a) * 0.8f;
    cine_shot(SHOT_LANTERN, 6.0f, eye, at, go); stage_link(e, eye, at); dark_q = (q + 1) & 3; om_lantern(); wwhd_log("ophion: the lantern scene"); log_i("  quarter", q); log_i("  step", (int)wwhd_logic_step());
}
/* the scene's last picture: a dark lantern with its mark: the thing to hit */
static void demo_end(Eel* e) {
    static u32 cut; if (!C.on || C.kind != SHOT_LANTERN) { cut = 0; return; }
    if (C.skip && demo_seen) { if (e->up == A_DEMO) { down(e); e->phi = wrap(((f32)((e->bit + 2) & 3) * 90.0f + 45.0f) * (PI / 180.0f)); e->rr = RING; e->next = A_LUNGE; e->turn = 0; e->demo_t = 0; place(e); } if (!shown_q) { rime_light(lan_addr[(dark_q + 3) & 3], 1); shown_q = (u32)((dark_q + 3) & 3) + 1; shown_t = 3.0f; } cine_end(); return; }
    if (C.t >= 4.1f && !cut) {
        f32 a = ((f32)dark_q * 90.0f + 45.0f) * (PI / 180.0f), c = cosine(a), s = sine(a), L[3]; int i; cut = 1; demo_seen = 1; lantern_spot(dark_q, L); L[1] = 1600.0f;
        C.eye[0] = ARENA_X + 90.0f * c + 160.0f * s; C.eye[1] = 1500.0f + 150.0f; C.eye[2] = ARENA_Z + 90.0f * s - 160.0f * c; C.go[0] = c * 0.9f; C.go[1] = 0; C.go[2] = s * 0.9f; C.fov = 34.0f; for (i = 0; i < 3; ++i) C.at[i] = cine_look[i] = L[i];
        wwhd_log("ophion: the scene ends on a dark lantern"); log_i("  quarter", dark_q);
    }
}
static void demo_step(Eel* e, f32 dt) {
    f32 t0 = e->demo_t, t = e->demo_t += dt, w[3]; int q = (int)e->bit; e->y = WATER_Y;
#define AT(s) (t0 < (s) && t >= (s))
    if (AT(0.15f)) { w[0] = e->ux; w[1] = WATER_Y; w[2] = e->uz; ophfx_ring(&fx, w[0], w[2], 0.5f); snd(EV_RISE, w); }
    if (AT(1.3f)) play(e, C_look, 0.15f);
    if (((u32)(t * 30.0f) % 9) == 0) splash(0x3D, e->ux, WATER_Y + 3.0f, e->uz, 2.0f, 1, 0);
    if (AT(1.6f)) { lantern_spot(q, w); rime_light(lan_addr[q], 1); shown_q = q + 1; shown_t = 0; light_flare(w); snd(EV_LIGHT, w); wwhd_log("ophion: the lantern lights up by itself"); }
    if (AT(1.75f)) { play(e, C_flinch, 0.12f); spot_of(PT_HEAD, w); snd(EV_SHY, w); shake(3); }
    if (AT(2.65f)) play(e, C_cower, 0.1f);
#undef AT
    if (e->clip == C_cower && clip_over(e)) { f32 keep = e->demo_t; down(e); e->phi = wrap(((f32)((q + 2) & 3) * 90.0f + 45.0f) * (PI / 180.0f)); e->rr = RING; e->next = A_LUNGE; e->turn = 0; (void)keep; e->demo_t = 0; place(e); return; }
    if (!C.on && t > 4.3f && e->clip != C_cower) { down(e); e->demo_t = 0; return; }
    place(e);
}
static void mask_bursts(Eel* e) { f32 w[3]; e->bit = 51; debris_go(e, e->phase); dress(e, e->phase, 0); shake(6); spot_of(PT_GEM, w); snd(EV_GOLD, w); wwhd_log("ophion: a piece of the mask breaks off"); }
static void up_step(Eel* e, f32 dt) {
    f32 lk[3] = {0, 0, 0}; int here = link_xyz(lk);
    e->y = WATER_Y;
    if (e->up != A_DEMO && e->bit == 0 && frame_of(e) >= 2) { e->bit = 1; rises(e, 0.9f); }
    if (e->up == A_DEMO) { demo_step(e, dt); zones(e, 0); return; }
    if (e->clip == C_burst_caught) { zones(e, 0); if (frame_of(e) >= 22 && e->bit == 50) mask_bursts(e); if (clip_over(e)) { down(e); e->next = A_STARS; e->turn = 0; e->cool_t = e->lead_in == 1 ? WAIT2_S - WARN_S - 1.0f : 0; if (e->lead_in == 1) e->lead_in = 0; return; } place(e); return; }
    if (e->up == A_LUNGE) lunge_step(e, dt, lk, here); else if (e->up == A_SWEEP) sweep_step(e, dt, lk, here); else if (e->up == A_TAIL) tail_step(e, lk, here); else breath_step(e, dt, lk, here);
    if (e->up) place(e);
}
/* a frost throw in the opening after a lunge: he slumps off the stone (clips slump, slump_out: in the place and pose he is frozen in) and
 * freezes at the foot of the bank */
static void slump(Eel* e) {
    f32 a = arctan2(e->uz - ARENA_Z, e->ux - ARENA_X), r = sqrt_f((e->ux - ARENA_X) * (e->ux - ARENA_X) + (e->uz - ARENA_Z) * (e->uz - ARENA_Z)); int in = r < 760.0f;
    f32 ahead = in ? -30.0f : 75.0f;
    e->sx = e->ux + ahead * sine(e->uyaw); e->sz = e->uz + ahead * cosine(e->uyaw); e->syaw = wrap(e->uyaw + (in ? -PI / 2 : PI / 2)); e->s_t = 0.001f;
    e->phi = a; e->rr = in ? SLUMP_DAIS : SLUMP_BANK; e->turned = 0; bite(e, 0, 0); play(e, in ? C_slump : C_slump_out, 0); e->up = A_LUNGE; e->ux = e->sx; e->uz = e->sz; e->uyaw = e->syaw; e->y = WATER_Y - FREEZE_SINK; zones(e, 0);
    snd_head(EV_FREEZE); place(e); wwhd_log("ophion: frozen in the opening after the lunge");
}
static void slump_step(Eel* e, f32 dt) {
    f32 k = ((e->s_t += dt) - 0.1f) / 0.4f, tx = ARENA_X + e->rr * cosine(e->phi), tz = ARENA_Z + e->rr * sine(e->phi), s;
    k = k < 0 ? 0 : k > 1 ? 1 : k * k * (3 - 2 * k); e->ux = e->sx + (tx - e->sx) * k; e->uz = e->sz + (tz - e->sz) * k; e->uyaw = wrap(e->syaw + wrap(PI - e->phi - e->syaw) * k);
    if (!clip_over(e)) { place(e); return; }
    e->s_t = 0; e->up = 0; splash_at(e, 1.6f); e->y = WATER_Y - FREEZE_SINK; freeze(e, FREEZE_S, 0, FREEZE_SINK, 0); zones(e, 1);
    for (s = -1; s <= 1; s += 2) { f32 b = e->phi + s * 150.0f / e->rr; rime_relay_floe(ARENA_X + e->rr * cosine(b), WATER_Y, ARENA_Z + e->rr * sine(b), ROOM); }
}

/* the frost hint: with the dais hint, while the Boomerang is not in its frost mode (port item modes: ZR while aiming switches it) */
#define ZR_HINT_S 6.0f
static f32 zr_hint_t;
static const char zr_hint[] = "Aim the Boomerang and press ZR to switch it to frost.";
/* ---- the name card, as the Lampwarden's: for 3.5 s from the first time he breaks the surface ---- */
static const char name1[] = "OPHION", name2[] = "The Star-Eel of the Frozen Sky";
static wwhd_hud_element name_el;
#define CARD_W 300.0f        /* so wide at most: then Link's boots begin */
/* the lines stand in the game's own menu letters where the port can (else in the port's font) */
static void card_line_w(u32 list, const char* text, u32 bytes, f32 x, f32 y, f32 size, f32 most, u32 rgb, u32 alpha, f32 o) {
    static const signed char at[8][2] = {{-10, 0}, {10, 0}, {0, -10}, {0, 10}, {-7, -7}, {7, -7}, {-7, 7}, {7, 7}}; int i; f32 w = wwhd_hud_text_width(WWHD_HUD_FONT_MENU, text, bytes, size); if (w > most) size *= most / w;
    name_el = (wwhd_hud_element){.kind = WWHD_HUD_TEXT, .anchor = WWHD_HUD_TOP_LEFT, .thickness = 1, .u1 = 1, .v1 = 1, .image = WWHD_HUD_FONT_MENU, .size = size, .text = text, .text_bytes = bytes};
    name_el.rgba = 0x081022u << 8 | (alpha * alpha / 255 * 3 / 5); for (i = 0; i < 8; ++i) { name_el.x = x + (f32)at[i][0] * 0.1f * o; name_el.y = y + (f32)at[i][1] * 0.1f * o; wwhd_hud_emit(list, &name_el); }
    name_el.rgba = rgb | alpha; name_el.x = x; name_el.y = y; wwhd_hud_emit(list, &name_el);
}
static void card_line(u32 list, const char* text, u32 bytes, f32 x, f32 y, f32 size, u32 rgb, u32 alpha, f32 o) { card_line_w(list, text, bytes, x, y, size, CARD_W, rgb, alpha, o); }
void ophion_hud(u32 list) {   /* called by lampwarden.c's HUD callback (a mod has one) */
    const Eel* e = live_eel; f32 a; u32 alpha;
    if (e && zr_hint_t > 0) {   /* the frost hint, lower left as the Lampwarden's hints: softly in and out */
        a = zr_hint_t > ZR_HINT_S - 0.5f ? (ZR_HINT_S - zr_hint_t) / 0.5f : zr_hint_t < 0.8f ? zr_hint_t / 0.8f : 1.0f; if (a < 0) a = 0; alpha = (u32)(a * 255.0f);
        card_line_w(list, zr_hint, sizeof zr_hint - 1, 88, 628, 24, 820, 0xE8F6FF00u, alpha, 1.8f);   /* as wide as the Lampwarden's hints */
    }
    if (!e || e->card_t <= 0 || e->card_t >= 3.5f) return;
    a = e->card_t < 0.5f ? e->card_t / 0.5f : e->card_t > 2.9f ? (3.5f - e->card_t) / 0.6f : 1.0f; if (a < 0) a = 0; alpha = (u32)(a * 255.0f);
    /* lower left, no box: the letters with a thin dark outline */
    card_line(list, name1, sizeof name1 - 1, 48, 552, 60, 0xE8F6FF00u, alpha, 2.5f); card_line(list, name2, sizeof name2 - 1, 50, 622, 26, 0xF0D27A00u, alpha, 1.8f);
}
/* ---- when he comes up: chosen WARN_S ahead, while the water boils there (M.at) ---- */
static int any_lamp(void) { int k; for (k = 0; k < LAMPS; k++) if (sw_on(SW_LAMP0 + k)) return 1; return 0; }
static void choose(Eel* e) {
    f32 p[3]; int lits = e->phase == 3 ? burning() : 0; f32 wait = e->phase == 1 ? SWIM_S : e->phase == 2 ? WAIT2_S : WAIT3_S; u32 what = e->next;
    if (lits >= 3 && e->clip == C_swim) e->corner_t += 1.0f / 30.0f; else e->corner_t = 0;
    if (e->clip != C_swim || e->warn || e->fleeing || link_out(e) || event_running() || C.on || e->rest || (e->hit_t < HIT_WAIT_S && !(e->phase == 2 && !e->turn)) || fx_busy()) return;
    if (e->phase == 3 && lits >= 3) {           /* cornered */
        int q = dark_quarter(e); if (quarter_of(e->phi) != q || e->corner_t < CORNER_S) return;
        e->corner = 1; e->bphi = wrap(((f32)(q + 1) * 90.0f - 8.0f) * (PI / 180.0f)); e->warn = A_BREACH; log_i("ophion: cornered by three lanterns, quarter", q);
    } else {
        if (e->cool_t < wait - WARN_S) return;
        if (e->phase == 2 && any_lamp()) return;                 /* never while a lamp is locked */
        if (what == A_BREACH) { e->bphi = wrap(e->phi - SPEED / RING * WARN_S); e->warn = A_BREACH; }
        else {
            if (!attack_place(e, what, p)) {                     /* Link is on the outer floor: the dais's attacks can't reach him there */
                what = e->phase == 2 ? A_STARS : A_LUNGE; if (!attack_place(e, what, p)) return;
            }
            e->warn = what; set_warn(p[0], p[1]);
            if (what == A_BREATH) { f32 a = p[0]; e->breath_side = burns(quarter_of(a + PI / 2)) && !burns(quarter_of(a - PI / 2)); }   /* from the dark toward the light */
        }
    }
    if (e->warn == A_BREACH) set_warn(wrap(e->bphi - SPEED / RING * 0.9f), RING);
    e->warn_t = 0;
    if (rime_logging()) { wwhd_log("ophion: the water boils for the"); wwhd_log(attack_name[e->warn]); log_i("  x", (int)M.at[0]); log_i("  z", (int)M.at[2]); }
}
static void warned(Eel* e, f32 dt) {
    f32 p[3]; if (!e->warn) return;
    if (link_out(e)) { e->warn = 0; e->cool_t = 1.5f; if (rime_logging()) wwhd_log("ophion: Link is out on the water: he stays under"); return; }
    if (e->phase == 2 && any_lamp()) { e->warn = 0; return; }
    if (e->warn == A_LUNGE) {   /* the place goes with Link for the first 1.4 s, at walking pace; the rings race to it */
        if (!attack_place(e, A_LUNGE, p)) { e->warn = 0; e->cool_t = 2.0f; return; }
        if (e->warn_t < 1.4f) warn_toward(p[0], p[1], 220.0f * dt);
        { f32 a = arctan2(M.at[2] - ARENA_Z, M.at[0] - ARENA_X), d = wrap(a - e->phi), m = 2.4f * dt; if (p[2] > 0) e->phi = wrap(e->phi + (d > m ? m : d < -m ? -m : d)); }
    }
    if (e->warn == A_STARS) set_warn_keep(e->phi, RING);
    if ((e->warn_t += dt) < WARN_S) return;
    if (e->phase == 3 && e->warn != A_BREACH && burns(quarter_of(arctan2(M.at[2] - ARENA_Z, M.at[0] - ARENA_X)))) { e->warn = 0; e->cool_t = 2.0f; return; }   /* a lantern was lit there meanwhile */
    if (e->warn == A_BREACH) { e->phi = e->bphi; e->rr = RING; e->spin = 1; e->turned = 0; play(e, C_breach, 0.1f); log_i("ophion: breach in quarter", quarter(e)); }
    else if (e->warn == A_STARS) { e->bit = 0; e->spin = 1; e->turned = 0; play(e, C_stars, 0.2f); wwhd_log("ophion: the stars"); log_i("  step", (int)wwhd_logic_step()); }
    else { f32 x = M.at[0] - ARENA_X, z = M.at[2] - ARENA_Z; u32 w = e->warn; set_up(e, w, arctan2(z, x), sqrt_f(x * x + z * z)); play(e, w == A_LUNGE ? C_lunge : w == A_SWEEP ? C_sweep : w == A_TAIL ? C_tailwave : e->breath_side ? C_breath_in_r : C_breath_in, 0.0f); e->bit = 0; e->slide = 0; e->y = WATER_Y; e->life = 0; }
    e->warn = 0; e->cool_t = 0;
}
static void camera_at(Eel* e, const f32 w[3]) {   /* the boss camera on a point of the world */
    f32 a = yaw_rad(e), s = sine(a), c = cosine(a), dx = w[0] - at_x(e), dz = w[2] - at_z(e);
    wwhd_actor_camera_frame(e->handle, "WindBoss", c * dx - s * dz, w[1] - e->y, s * dx + c * dz, WWHD_CAMERA_LOCK);
}

/* ---- the water answers him (ophion_fx.c): the still water moves, it boils where he will come, closes over him when he dives, and a wake
 * follows him where he may be seen: fleeing from a light, tired, at the surface with the stars; never between his attacks ---- */
static void water_step(const Eel* e) {
    static const struct { u8 clip, frame, size; } dive[] = {{C_breach, 82, 10}, {C_snap, 23, 9}, {C_slip, 23, 9}, {C_tear, 27, 9}, {C_sink, 24, 9}, {C_cower, 23, 9}, {C_free_caught, 26, 9}, {C_free_pant, 26, 9}, {C_burst_caught, 66, 10}, {C_death_thrash, 83, 12}};
    static u32 was_clip, was_f; u32 f = frame_of(e), i; f32 w[3], a = yaw_rad(e);
    if (!fx.magic) return; ophfx_sea(&fx, e->phase > 3 ? 3 : e->phase); if (e->warn) {      /* where his body will come through: behind his place, which is further out from the middle */
        f32 x = M.at[0] - ARENA_X, z = M.at[2] - ARENA_Z, q = sqrt_f(x * x + z * z) + 1.0f, o = e->warn == A_BREACH || e->warn == A_STARS ? 0.0f : 110.0f; ophfx_boil(&fx, M.at[0] + x / q * o, M.at[2] + z / q * o, e->warn_t / WARN_S);
    }
    if (e->up && !e->frozen && (f % 10) == 3) {      /* where his body goes through the water while he stands: rings run out from it, so that one sees that it goes on below (it looked like a stump set on the water) */
        static u32 told; if (ophfx_exit(e->handle, w)) { splash(0x3D, w[0], WATER_Y + 3.0f, w[2], 1.1f, 1, 0); if ((f % 20) == 3) splash(0x23, w[0], WATER_Y + 4.0f, w[2], 0.45f, 0, 1); }
        else if (f > 20 && told != e->clip + 1) { told = e->clip + 1; wwhd_log("ophion: no part of him goes through the water in"); wwhd_log(clip_name[e->clip]); }
    }
    if (e->clip != was_clip) { was_clip = e->clip; was_f = 0; }
    for (i = 0; i < sizeof dive / sizeof dive[0]; ++i) if (e->clip == dive[i].clip && was_f < dive[i].frame && f >= dive[i].frame) { spot_of(PT_HEAD, w); w[1] = WATER_Y; ophfx_dive_of(&fx, e->handle, (f32)dive[i].size * 0.1f); snd(EV_DIVE, w); }
    was_f = f;
    if (!e->frozen && !e->up && !e->dying && ((e->clip == C_swim && e->fleeing) || e->clip == C_swim_tired || (e->clip == C_stars && f < 92))) ophfx_wake(&fx, at_x(e), at_z(e), sine(a), cosine(a), e->fleeing ? 960.0f : 140.0f);
}
/* ---- the opening: every strike on the gem counts until STRIKES have landed or OPEN_S is over; a round's last one ends it at once ---- */
/* The push when he breaks free: up to 10 steps, about 90 units, and never over an edge: before every step the game's own ground check
 * (with Link's, put back afterwards) must find ice or stone 45 units ahead. If there is none that way it tries the ways beside it, then stands.
 * (setOutPower alone moves him for one step only.) */
WWHD_GAME_FUNC(0x02008974, f32, bg_ground_cross, (u32 bgs, u32 check));
extern u32 rime_floes_hold;        /* mod.c: until this logic step no floe cracks under Link */
static u32 push_n, push_seen; static f32 push_a;
static f32 ground_at(u32 l, f32 x, f32 y, f32 z) {
    volatile u32* c = (volatile u32*)(l + 0xB14); u32 save[21]; int i; f32 g; for (i = 0; i < 21; ++i) save[i] = c[i];
    wf(l + 0xB14 + 0x24, x); wf(l + 0xB14 + 0x28, y); wf(l + 0xB14 + 0x2C, z); g = bg_ground_cross((u32)wwhd_play_get() + 0x12A0, l + 0xB14);
    for (i = 0; i < 21; ++i) c[i] = save[i]; return g;
}
#define ICE_FLAT (WATER_Y + 14.0f)      /* a floe's flat top is 20 over the water; its rim slopes down, and Link slid off it half a second to two after the push (y1) */
static int firm(u32 l, const f32 lk[3], f32 a, f32 d) { f32 g = ground_at(l, lk[0] + d * sine(a), lk[1] + 60.0f, lk[2] + d * cosine(a)); return g > ICE_FLAT && g > lk[1] - 40.0f && g < lk[1] + 60.0f; }
/* his head is solid while it lies or hangs where Link can walk: from the skull to the snout, 60 units thick; Link is moved out of it, never over an edge */
static void solid_head(const Eel* e) {
    f32 lk[3], ax, az, bx, bz, k, x, z, d, out, lo, hi; u32 l = link_actor(); int i; static const f32 turn[5] = {0, 0.6f, -0.6f, 1.2f, -1.2f};
    if (!l || C.on || event_running() || e->done || !seen_ok || !(e->frozen || e->dying || e->clip == C_pant || e->clip == C_hang || e->clip == C_caught || e->clip == C_slump || e->clip == C_slump_out || e->clip == C_caught_down) || !link_xyz(lk)) return;
    ax = seen[PT_SKULL][0]; az = seen[PT_SKULL][2]; bx = seen[PT_HEAD][0]; bz = seen[PT_HEAD][2];
    lo = seen[PT_SKULL][1] < seen[PT_HEAD][1] ? seen[PT_SKULL][1] : seen[PT_HEAD][1]; hi = seen[PT_SKULL][1] + seen[PT_HEAD][1] - lo; if (lo - 60.0f > lk[1] + 80.0f || hi + 60.0f < lk[1]) return;
    k = ((lk[0] - ax) * (bx - ax) + (lk[2] - az) * (bz - az)) / ((bx - ax) * (bx - ax) + (bz - az) * (bz - az) + 1.0f); if (k < 0) k = 0; if (k > 1) k = 1;
    x = lk[0] - ax - k * (bx - ax); z = lk[2] - az - k * (bz - az); d = sqrt_f(x * x + z * z); out = 85.0f - d; { static u32 in; if (d < 50.0f) { ++in; if (rime_logging() && in == 8) { log_i("ophion: Link has been in his head for 8 steps, units from its middle", (int)d); } } else in = 0; }
    if (out <= 0.5f) return; if (out > 20.0f) out = 20.0f;
    k = d > 1.0f ? arctan2(x, z) : arctan2(ARENA_X - lk[0], ARENA_Z - lk[2]);
    for (i = 0; i < 5; ++i) { f32 g = ground_at(l, lk[0] + 30.0f * sine(k + turn[i]), lk[1] + 60.0f, lk[2] + 30.0f * cosine(k + turn[i])); if (g <= WATER_Y + 8.0f || g >= lk[1] + 60.0f || (g < lk[1] - 40.0f && g < 1440.0f)) continue;      /* (also in the jump he makes by himself at the dais's edge: he bumps against the head and is back on the dais, a1) */
        set_out_power((void*)l, out, (s16)(s32)((k + turn[i]) * (32768.0f / PI)), 0); return; }
}
/* a swing doesn't carry Link off the ice beside the gem: while he strikes in an opening, with ice under him and none ahead, his step is taken back */
static void edge_hold(const Eel* e) {
    static f32 was[3], px, pz; f32 lk[3], dx, dz, v, a; u32 l = link_actor(); if (!l || !link_xyz(lk)) return;
    dx = lk[0] - was[0] - px; dz = lk[2] - was[2] - pz; was[0] = lk[0]; was[2] = lk[2]; px = pz = 0;      /* his own step, without what was taken back of it */
    if (!e->frozen || C.on || event_running() || !*(volatile u8*)(l + 0x3AC)) return; v = sqrt_f(dx * dx + dz * dz); if (v < 1.0f || v > 60.0f) return; a = arctan2(dx, dz);
    if (ground_at(l, lk[0], lk[1] + 60.0f, lk[2]) > WATER_Y + 8.0f && ground_at(l, lk[0] + (v + 22.0f) * sine(a), lk[1] + 60.0f, lk[2] + (v + 22.0f) * cosine(a)) <= ICE_FLAT) { px = -dx; pz = -dz; set_out_power((void*)l, v, (s16)(s32)(a * (32768.0f / PI)) + (s16)0x8000, 0); if (rime_logging()) log_i("ophion: a swing held at the edge, speed", (int)v); }
}
static void push_link(const f32 from[3]) {
    f32 lk[3], dx, dz; if (!link_actor() || !link_xyz(lk)) return; dx = lk[0] - from[0]; dz = lk[2] - from[2];
    if (dx * dx + dz * dz < 420.0f * 420.0f && lk[1] > WATER_Y + 8.0f) { push_n = 10; push_a = arctan2(dx, dz); push_seen = 90; log_i("ophion: the push from the side, degrees", (int)(push_a * 57.3f)); }
}
static void push_step(void) {
    static const f32 turn[7] = {0, 0.5f, -0.5f, 1.0f, -1.0f, 1.5f, -1.5f}; f32 lk[3]; u32 l; int i;
    if (push_seen && link_xyz(lk)) { if (lk[1] < WATER_Y - 4.0f) { wwhd_log("ophion: Link is in the water after the push"); log_i("  steps after it", 90 - (int)push_seen); push_seen = 0; } else if (!--push_seen) wwhd_log("ophion: Link stands dry after the push"); }
    if (!push_n || !(l = link_actor()) || !link_xyz(lk)) return;
    if (event_running()) { push_n = 0; return; }
    for (i = 0; i < 7; ++i) if (firm(l, lk, push_a + turn[i], 45.0f) && firm(l, lk, push_a + turn[i], 22.0f)) { push_a += turn[i]; set_out_power((void*)l, 1.6f * (f32)push_n, (s16)(s32)(push_a * (32768.0f / PI)), 0); --push_n; return; }
    log_i("ophion: the push ends at an edge, steps left", (int)push_n); push_n = 0;
}
static void frozen_step(Eel* e, f32 dt) {
    rime_floes_hold = (u32)wwhd_logic_step() + 120;      /* the ice under Link holds through the opening and 4 s after it */
    static const u8 ice_hit[3] = {C_hit_ice1, C_hit_ice2, C_hit_ice3}; u32 held = e->frozen == 2, loop = held ? (e->up == A_SWEEP ? C_caught_down : C_pant) : C_frozen, stage; static unsigned long long last_at; f32 w[3]; spot_of(PT_GEM, w);
    e->y += (e->want_y - e->y) * (held ? 0 : 0.25f); e->ice_t -= dt; if (e->open_t > 0) e->open_t += dt;
    if (e->want_strike) {
        unsigned long long now = wwhd_logic_step(); static u32 last_key; u32 play_ = (u32)wwhd_play_get(), l = play_ ? *(volatile u32*)(play_ + WWHD_GAME_INFO_OFFSET(0x5B34)) : 0, cut = l ? *(volatile u8*)(l + 0x3AC) : 0, key = cut | (l ? (u32)*(volatile u8*)(l + 0x3AD) << 8 : 0); e->want_strike = 0;
        if (now - last_at >= STRIKE_GAP && (key != last_key || now - last_at >= 14)) {      /* one swing counts once, however long the blade is in the gem */
            u32 hard = cut == 5 || cut == 8 || cut == 9 || cut == 10 || cut == 15 || cut == 16, last, worth;
            last_at = now; last_key = key; worth = (hard ? 2u : 1u) + (!rule_a && !e->n ? FIRST - 1u : 0u); e->hits += worth; ++e->n; if (e->open_t <= 0) e->open_t = 0.001f; e->hit_t = 0; if (test_push) e->hits = 1; last = e->hits >= HP[e->phase];
            log_i("ophion: the gem is struck, strikes in this round", (int)e->hits); log_i("  step", (int)now); log_i("  in this opening", (int)e->n); log_i("  cut and count", (int)key);
            blow(e, last ? BLOW_LAST : hard ? BLOW_HARD : BLOW_HIT, w); ophion_body_hit(&body, e->n & 1 ? 1.0f : -1.0f, last ? 1.0f : 0.5f);
            if (last) {
                snd(EV_HURT_BIG, w); om_stun(0);
                if (held) {      /* round 1: he bursts loose where he hangs; round 3: the model's clip lies along the ring at r 590, on the same angle */
                    e->phi = arctan2(e->uz - ARENA_Z, e->ux - ARENA_X); e->turned = 0; if (e->phase == 3) { e->rr = 590.0f; e->up = 0; }
                }
                e->frozen = 0; zones(e, 0); dress(e, e->phase, 0); e->cool_t = 0; e->corner = 0; if (e->phase < 3) play(e, held ? C_burst_caught : C_hurt_hard, 0.1f);
                next_phase(e); if (e->phase == 4 && held) play(e, C_death_pant, 0); if (e->phase < 4) { cine_start(e, 2.5f); e->bit = 50; e->dress = (e->phase - 1) & 3; } return;
            }
            snd(EV_HURT, w); if (e->phase == 1 && e->hits >= HORN_AT && e->hits - worth < HORN_AT) { static f32 m[12]; if (wwhd_actor_bone_matrix(e->handle, wwhd_actor_bone(e->handle, "hornR"), m)) ophfx_piece(&fx, OPHFX_HORN, m); ophfx_sparks(&fx, w, 8, 12.0f); snd(EV_GOLD, w); }
            play(e, held ? (e->up == A_SWEEP ? (e->n & 1 ? C_hit_caught1 : C_hit_caught2) : (e->n & 1 ? C_hit_pant1 : C_hit_pant2)) : ice_hit[e->n > 3 ? 2 : e->n - 1], 0.05f);
        }
    }
    { f32 left = e->open_t > 0 && OPEN_S - e->open_t < e->ice_t ? OPEN_S - e->open_t : e->ice_t; int warn = left < OPEN_WARN_S || e->n >= STRIKES;
      if (e->n >= STRIKES && left > 0.5f) { e->ice_t = 0.45f; left = 0.45f; }
      if (clip_over(e) && e->clip != loop && e->clip != C_crack) {
          play(e, loop, 0.08f);
          if (held && loop == C_caught_down) { wwhd_actor_play(e->handle, "caught_down", 0.08f, 0, (f32)(CAUGHT_DOWN_N - 1), WWHD_PLAY_RESTART); e->clip_t = (f32)(CAUGHT_DOWN_N - 1) / 30.0f; e->hang_t = 1; }      /* he lies where he lay */
          else if (held) wwhd_actor_play_speed(e->handle, 0);
      }
      if (e->clip == C_caught_down && !(e->hang_t > 0) && frame_of(e) >= CAUGHT_KNOCK) { f32 q[3]; e->hang_t = 1; spot_of(PT_HEAD, q); snd(EV_SLAM, q); shake(4); ophfx_sparks(&fx, q, 8, 10.0f); wwhd_log("ophion: the head is down on the edge, the gem"); log_i("  r", (int)sqrt_f((w[0] - ARENA_X) * (w[0] - ARENA_X) + (w[2] - ARENA_Z) * (w[2] - ARENA_Z))); log_i("  y", (int)w[1]); }
      if (warn && !held && e->clip == C_frozen) { play(e, C_crack, 0.1f); snd(EV_CRACK, w); }
      stage = warn ? 3 : e->n >= 2 ? 2 : 1; dress(e, e->phase, stage);
      if (left <= 0) {   /* he breaks free, throws Link back a little and dives */
          if (test_push) { static u32 side; u32 l = link_actor(); f32 q[3] = {w[0], 0, w[2]}; int t; f32 lk[3]; if (l && link_xyz(lk)) for (t = 0; t < 8; ++t) { f32 a = (f32)(side++ & 7) * (PI / 4); q[0] = w[0] + 100.0f * sine(a); q[2] = w[2] + 100.0f * cosine(a); q[1] = ground_at(l, q[0], 1450.0f, q[2]); if (q[1] > WATER_Y + 8.0f && q[1] < 1450.0f) { link_put(l, q, *(volatile s16*)(l + 0x32A)); log_i("ophion: test: Link put on side", (int)((side - 1) & 7)); break; } log_i("ophion: test: no ice on side", (int)((side - 1) & 7)); } }
          wwhd_log("ophion: he breaks free, strikes landed"); log_i("  ", (int)e->n); snd(EV_FREE, w); shake(5); push_link(w); zones(e, 0); thaw(e, C_breakout); e->bit = 9; if (e->phase == 2) { int k; e->lamps_armed = 0; for (k = 0; k < LAMPS; k++) { f32 q[3]; spot_of(PT_LAMP1 + k, q); rime_light(lamp(k), 0); ophfx_sparks(&fx, q, 8, 11.0f); snd(EV_OUT, q); } }      /* all three are to be locked again */  return;
      } }
    if (!held || e->clip != loop) place(e);
}

static void execute(wwhd_actor_handle h, void* data, f32 dt) {
    Eel* e = &the_eel; (void)data;
    st.size = sizeof st; st.version = 1;
    if (!wwhd_actor_get(h, &st) || (st.flags & WWHD_ACTOR_SCENE_OWNED) || !(dt > 0 && dt <= .25f)) return;
    no_check(h); if (!e->done) want_banks(); om_step(MIX_MUSIC); sfx_step(); push_step(); solid_head(e); edge_hold(e);
    if (C.on) rime_floes_hold = (u32)wwhd_logic_step() + 120;
    live_eel = e;
    if (!e->started && !e->done && (!link_in_arena() || event_running())) return;   /* waits for Link */
    if (e->done) { e->show_gem = 0; if (link_in_arena()) mood(e, dt); return; }
    if (!e->started) {
        e->started = 1; om_logging_on(); park_lamps(); e->hit_t = 99; e->rr = RING; e->rest = 1;
        if (e->phase >= 2) { om_round(e->phase); if (e->phase == 3) e->lead_in = 2; e->awake = 2; e->card_t = 9.0f; }      /* (test options), or put back from the water */
        if (e->back) { if (e->phase == 1) om_start(); e->awake = 2; e->cool_t = -2.0f; e->hit_t = 0; e->card_t = 9.0f; }
        if (!e->awake) om_bed();
        log_i("ophion: the room, phase", (int)e->phase); log_i("  step", (int)wwhd_logic_step());
    }
    {   /* where Link is: on the dais with both feet; resting since he was in the water until he stands on a jetty or the dais */
        f32 lk[3]; if (link_xyz(lk)) {
            f32 rl = sqrt_f((lk[0] - ARENA_X) * (lk[0] - ARENA_X) + (lk[2] - ARENA_Z) * (lk[2] - ARENA_Z)); int up = rl < DAIS_R && lk[1] > 1478.0f && lk[1] < 1503.0f;
            e->on_dais = up ? e->on_dais + 1 : 0; if (lk[1] < WATER_Y + 12.0f) e->rest = 1; else if (e->on_dais > 8 || (rl > 1035.0f && rl < WATER_R && lk[1] < 1495.0f)) e->rest = 0;
        }
    }
    e->clip_t += dt; e->phase_t += dt; e->cool_t += dt; e->hit_t += dt; if (e->card_t > 0) e->card_t += dt;
    if (link_in_arena()) { mood(e, dt); if (e->awake == 2) keep_round(e); }
    flash_step(e);
    if (e->warn) snd_on(EV_BOIL, M.at); if (M.say) { snd(EV_BURST, M.say_at); if (M.say == 2) { snd(EV_ROAR, M.say_at); ophfx_breach_of(&fx, e->handle, 1.1f); } M.say = 0; }
    water_step(e);
    { f32 lk[3]; if ((e->up || e->clip == C_stars || fx_busy()) && link_xyz(lk)) watch_hits(e, lk); else e->life = 0; }

    if (e->dying) {   /* the death, in sight; then he sinks away and only then the chest comes (its camera hid the death) */
        int thrash = e->clip == C_death_thrash || e->clip == C_death_pant;
        if (e->clip == C_death_pant && clip_over(e)) { play(e, C_death_thrash, 0); wwhd_actor_play(h, "death_thrash", 0, 1.0f, 24.0f, WWHD_PLAY_RESTART); e->clip_t = 24.0f / 30.0f; thrash = 1; }
        if (thrash && frame_of(e) >= 58 && e->bit != 77) { e->bit = 77; wwhd_actor_material_texture(h, "gem", "gem-dead"); wwhd_actor_material_glow(h, "gem", 0.3f); snd_head(EV_GEMDIES); shake(6); }
        if (e->clip == C_death_thrash && clip_over(e)) play(e, C_death_sink, 0.25f);
        e->show_gem = thrash && frame_of(e) < 58; place(e); cine_step(dt);
        if (e->clip == C_death_sink && e->clip_t > 4.2f) { e->done = 1; om_game_fanfare(); sw_set(SW_HEART, 1); wwhd_log("ophion: gone, heart-dais on");
            wwhd_actor_camera_frame(h, 0, 0, 0, 0, 0); zones(e, 0); e->show_gem = 0; move_crystal(gem(), ARENA_X, 500.0f, ARENA_Z); e->y = WATER_Y - 3000.0f; place(e); }
        else if (!C.on) wwhd_actor_camera_frame(h, "WindBoss", 0, 300, 0, WWHD_CAMERA_LOCK);
        return;
    }
    /* the boss camera on the brow gem; not while Link aims or is out on the water (it swims deep then, and a camera
     * turning after it bent his runs along the floes: r7a5) */
    demo_end(e); cine_step(dt);
    if (e->awake < 2) {      /* the room is still; he rises when Link has reached the dais */
        e->show_gem = 0; e->show_lamps = 0; zones(e, 0);
        if (e->awake == 1) { enter_step(e, dt); return; }
        /* he doesn't find the way: from 45 s on, every 9 s, the dais shines and the water beside it stirs */
        { static f32 hint; f32 w[3] = {ARENA_X, 1590.0f, ARENA_Z}; if (e->wait_t < HINT_S || e->on_dais) hint = 0; else if ((hint -= dt) <= 0) { hint = 9.0f; light_flare(w); w[0] += 430.0f * cosine(e->phi); w[2] += 430.0f * sine(e->phi); w[1] = WATER_Y; snd(EV_BOIL, w); wwhd_log("ophion: the hint toward the dais");
            if (wwhd_item_mode_is("rime-boomerang") <= 0) { zr_hint_t = ZR_HINT_S; wwhd_log("ophion: the frost hint (ZR)"); } }   /* the Boomerang not in its frost mode: say how to switch */
          if (zr_hint_t > 0) zr_hint_t -= dt; }
        e->wait_t += dt; swim_on(e, dt); e->y = WATER_Y - DIVE_DEPTH; place(e); if (e->on_dais > 10 && seen_ok && !event_running()) enter_start(e);
        return;
    }
    if (seen_ok && !C.on && !link_aiming() && !event_running() && (e->frozen || !link_out(e))) {
        f32 w[3]; spot_of(PT_GEM, w); if (e->up == A_SWEEP && e->clip == C_sweep) to_world(e, 0, 300.0f, 80.0f, w); else if (e->clip == C_swim && !e->up) w[1] += e->hide; if (e->clip == C_caught) w[1] += 110.0f;      /* (his brow and the mark stay in the picture) */
        /* the camera follows calmly: the head is thrown about in the sweep and the lunge, and the picture jumped with it */
        { static f32 c[3]; static unsigned long long last; unsigned long long now = wwhd_logic_step(); f32 dx = w[0] - c[0], dz = w[2] - c[2], k = now - last > 2 || dx * dx + dz * dz > 1200.0f * 1200.0f ? 1.0f : 0.16f; int i; for (i = 0; i < 3; ++i) { c[i] += (w[i] - c[i]) * k; w[i] = c[i]; } last = now; }
        if (w[1] < CAM_LOW && link_xyz(lk_) && lk_[1] > WATER_Y + 90.0f) w[1] = CAM_LOW;
        for (int i = 0; i < 3; ++i) cam_w[i] = w[i]; cam_at = wwhd_logic_step();
        camera_at(e, w); }
    e->show_gem = (e->phase != 2 || e->frozen) && e->clip != C_swim && e->clip != C_swim_tired; e->show_lamps = e->phase != 2 ? 0 : e->frozen ? 2u : e->turn || e->clip == C_stars;   /* round 2 opens with the stars: then everybody has seen his lamps */
    gem_glint(e, dt);
    if (e->frozen) { frozen_step(e, dt); return; }
    e->want_strike = 0;

    if (shown_q && (shown_t += dt) > 6.5f) { f32 w_[3]; lantern_spot((int)shown_q - 1, w_); snd(EV_OUT, w_); rime_light(lan_addr[shown_q - 1], 0); lan_t[shown_q - 1] = LANTERN_S; shown_q = 0; }
    lanterns_burn(e, dt);
    if (e->s_t > 0) { slump_step(e, dt); return; }
    if (e->up) {
        up_step(e, dt);
        if (e->want_freeze) {
            e->want_freeze = 0;
            if (e->up && (e->zones & 1)) {
                log_i("ophion: the frost throw freezes its head, step", (int)wwhd_logic_step());
                if (e->up == A_LUNGE) slump(e); else { freeze(e, FREEZE_S, 1, 0, 0); if (e->up == A_SWEEP) { play(e, C_caught_down, 0.1f); e->hang_t = 0; } zones(e, 1); }
            }
        }
        return;
    }
    /* the clips after a blow: out of the ice's place up and over, then under (the mask and its chains burst at 22 of hurt_hard) */
    if (e->clip == C_hurt || e->clip == C_hurt_right || e->clip == C_hurt_hard || e->clip == C_breakout) {
        u32 f = frame_of(e); f32 t = e->clip_t * 30.0f, n = (f32)clip_len[e->clip], a = t / 10.0f, b = (t - n + 18.0f) / 18.0f;
        a = a > 1 ? 1 : a; b = b < 0 ? 0 : b > 1 ? 1 : b; e->y = WATER_Y - FREEZE_SINK * (1 - 0.7f * a * a * (3 - 2 * a)) - 120.0f * b * b * (3 - 2 * b); e->hide = WATER_Y - e->y;
        if (e->clip == C_hurt_hard && f >= 22 && e->bit == 50) mask_bursts(e);
        if (clip_over(e)) { play(e, C_swim, 0.25f); e->cool_t = e->lead_in == 1 ? WAIT2_S - WARN_S - 1.0f : 0; if (e->lead_in == 1) e->lead_in = 0; }
        place(e); zones(e, 0); return;
    }

    /* under the dark water, on round the ring */
    if (e->clip == C_breach) e->phi = wrap(e->phi - (e->still ? 0 : SPEED / RING * dt)); else if (!e->still) swim_on(e, dt);
    {
        u32 f = frame_of(e); int lie = e->clip == C_stars && f < 92; f32 want = HIDE_DEPTH, k = dt * 5.0f;
        if (e->clip == C_breach && f < B_UNDER) want = 0;
        if (lie || (e->clip == C_swim_tired && e->phase == 2)) want = 0;
        if (e->clip != C_breach && link_out(e)) want = DIVE_DEPTH;
        e->hide += (want - e->hide) * (k > 1 ? 1 : k); if (e->clip == C_breach && f >= B_SURFACE && f < B_UNDER) e->hide = 0;
        e->y = WATER_Y - e->hide;
    }
    if (e->clip == C_stars) {   /* the lamps flare and shoot up; the stars come down by themselves (ophion_fx.h) */
        static const u8 fire[3] = {26, 46, 66}; u32 f = frame_of(e), k = e->bit;
        if (link_out(e) && k == 0) { play(e, C_swim, 0.3f); e->cool_t = 1.0f; place(e); return; }
        if (k < 3 && f >= fire[k]) { wwhd_actor_material_glow(h, k == 0 ? "lamp1" : k == 1 ? "lamp2" : "lamp3", 3.0f); star_up(k, seen[PT_LAMP1 + k]); if (k == 0) stars_go(e->phase == 3 ? 5 : 3); e->bit = k + 1; }
        if (clip_over(e)) { for (k = 0; k < 3; ++k) wwhd_actor_material_glow(h, k == 0 ? "lamp1" : k == 1 ? "lamp2" : "lamp3", 0.95f); play(e, e->phase == 2 ? C_swim_tired : C_swim, 0.3f); e->tired_t = 0; e->cool_t = 0; next_attack(e); }
    }
    if (e->clip == C_swim_tired && (e->tired_t += dt) > TIRED_S) play(e, C_swim, 0.4f);
    place(e);

    if (e->phase == 2) {   /* the lamps: three crystals float over them */
        int k, all = 1;
        static f32 on_t[LAMPS];      /* no lamp stays locked longer than the item's 20 s: one that did (its switch was still on after a load) would stop the round */
        for (k = 0; k < LAMPS; k++) {
            if (!sw_on(SW_LAMP0 + k)) { all = 0; on_t[k] = 0; } else if ((on_t[k] += dt) > wwhd_config_float("hold_seconds", 20.0f) + 6.0f) { on_t[k] = 0; rime_light(lamp(k), 0); sw_set(SW_LAMP0 + k, 0); log_i("ophion: a lamp was still locked after its time: let go, lamp", k + 1); }
        }
        if (!all) e->lamps_armed = 1;      /* (it waited for all three to be out: a quick player who locked each again as it went out never froze him again, za4) */
        if (all && e->lamps_armed && e->show_lamps) {
            f32 g[3]; wwhd_log("ophion: all three lamps rime-locked: it freezes and surfaces"); e->turned = 0;
            freeze(e, LAMP_FREEZE_S, 0, LAMP_SINK, 0); e->show_lamps = 2;
            for (k = 0; k < LAMPS; k++) { to_world(e, (f32)frozen_lamp[k][0], 0, (f32)frozen_lamp[k][2], g); floe_by(g, 0.0f); }
            to_world(e, frozen_gem[0], 0, frozen_gem[2], g); floe_by(g, 130.0f); floe_by(g, -130.0f);
            zones(e, 1); return;
        }
        zones(e, 0); warned(e, dt); choose(e); return;
    }
    /* R1 and R3: a breach: the head's zone is open while the head is up */
    /* round 3: the lantern scene right after the staged change, and again when none has burned for DEMO_S */
    if (e->phase == 3) {
        if (burning()) e->dark_t = 0; else e->dark_t += dt;
        if (e->clip == C_swim && !e->warn && !fx_busy() && !event_running() && link_in_arena() && (e->lead_in == 2 || (e->dark_t > DEMO_S && !link_out(e) && !link_aiming() && e->hit_t > 2.0f))) { e->lead_in = 0; demo_start(e); return; }
    }
    warned(e, dt); choose(e);
    if (e->up || e->clip == C_stars) { zones(e, 0); return; }
    if (e->clip == C_breach && (e->clip_t >= 4.4f || link_out(e))) { if (!e->corner) next_attack(e); play(e, C_swim, 0.25f); e->cool_t = 0; e->corner = 0; }
    if (e->clip == C_breach && frame_of(e) >= B_THROUGH && e->card_t <= 0) { e->card_t = 0.01f; if (rime_logging()) wwhd_log("ophion: the name card"); }
    { u32 f = frame_of(e); zones(e, e->clip == C_breach && f >= HEAD_UP0 && f <= HEAD_UP1 ? 1 : 0); }
    if (e->want_freeze) {
        f32 g[3]; e->want_freeze = 0;
        log_i("ophion: the frost throw freezes its head, step", (int)wwhd_logic_step());
        freeze(e, FREEZE_S, 0, FREEZE_SINK, 1); to_world(e, frozen_gem[0], 0, frozen_gem[2], g);
        floe_by(g, 130.0f); floe_by(g, -130.0f);     /* a relay floe either side of the head, along the radius */
        zones(e, 1);
    }
    if (rime_logging() && (e->step_log += dt) >= 1.0f) {
        e->step_log = 0; log_i("ophion: phase", (int)e->phase); log_i("  quarter", quarter(e)); log_i("  clip", (int)e->clip);
        { f32 lk[3]; if (link_xyz(lk)) { log_i("  link y", (int)lk[1]); log_i("  link r", (int)sqrt_f((lk[0] - ARENA_X) * (lk[0] - ARENA_X) + (lk[2] - ARENA_Z) * (lk[2] - ARENA_Z))); }
          log_i("  out on the water", link_out(e)); log_i("  y", (int)e->y); }
    }
}

static const wwhd_actor_behavior_v2 behavior = {{36, 2, 16, create, execute, 0, 0, on_hit}, posed};
/* called from mod.c's Link step: register once (only the dungeon package declares the actor) */
void ophion_step(void) {
    banks_step();
    if (C.on && !link_in_arena()) cine_end();
    if (M.on && !link_in_arena()) mood_off();
    if (kept.on && !link_in_arena()) kept.on = 0;
    { static u32 was; u32 here = (u32)link_in_arena(); if (was && !here) om_stop(0); was = here; }      /* he left the room */
    static u32 tries;
    if (registered || (tries++ % 60)) return;   /* once a second until it is declared (only the dungeon package does) */
    if (wwhd_actor_register("ophion", (const wwhd_actor_behavior_v1*)&behavior)) { fx_register(); if (!wwhd_actor_register("oph_light", &light_behavior)) wwhd_log("ophion: the lights' actor is missing"); sfx_init();
#ifdef OPHION_OWN_FILTER   /* in a tree whose lampwarden.c has none */
        wwhd_input_filter_register(ophion_pad);
#endif
        registered = 1; wwhd_log("ophion: registered"); }
}
