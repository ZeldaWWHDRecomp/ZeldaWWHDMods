/* SPDX-License-Identifier: MPL-2.0
 * ophion_fx.h: what Ophion's attacks send over the dais: the tail's wave with its calm strip, the falling stars with their marks, the
 * breath with the frost it leaves, sparks, and the pieces of the mask. (The caught chain is held tight by the clip itself.) One model (ophion_fx.glb, "detail": "high")
 * and one actor for all of it, standing in the arena's middle; every piece is a bone that is placed here. The rules (speeds, widths, times)
 * are the fight's (boss/fight4/ophion_fx.h); what is drawn and what hurts come from the same numbers.
 *
 *   create():   ophfx_start(&fx, h)            any reason, also RESTORED
 *   execute():  ophfx_step(&fx, h, link)       once a step, after the calls below; link: his place or 0. Costs nothing while nothing is shown
 *   ophfx_lines(&fx, blow, link)   the tail has risen: shows the strip that stays calm, beside Link, parallel to the way from the blow
 *                                  through the middle; ophfx_wave(&fx) when the tail strikes: the wave runs
 *   ophfx_stars(&fx, n)            n stars come down, 12 steps apart, each 45 steps after its mark appears (ophfx_star_up for the lamps' shots)
 *   ophfx_jet(&fx, mouth, dir)     every step while he breathes; what is out flies on by itself
 *   ophfx_sparks(&fx, at, n, up)   n (up to 10) golden sparks
 *   ophfx_piece(&fx, which, m)     a piece breaks off: m is its bone's matrix on him (wwhd_actor_bone_matrix), then hide that bone there
 *   THE WATER (all optional, any time; places are in the world, only x and z count; size 1 = his head going through the surface):
 *   ophfx_sea(&fx, round)          every step while the still water shall move by itself: slow low glints, tinted for the round (1 to 3)
 *   ophfx_boil(&fx, x, z, k)       every step of the warning: the water bulges and trembles there, k 0..1 how far it is; ends by itself
 *   ophfx_breach(&fx, x, z, size)  he breaks through: the game's crown of water, a ring wave and a lower second one, foam, falling drops
 *   ophfx_breach_of(&fx, ophion, size), ophfx_dive_of(&fx, ophion, size)   the same two, at the place where his body goes through the water just now, read from his
 *                                  bones (ophion: his handle). Better than a place beside the actor: the crown then stands round his neck and stays there while he rises
 *   ophfx_dive(&fx, x, z, size)    he goes under: the hole, the splash that closes over it, the ring wave, foam and bubbles
 *   ophfx_ring(&fx, x, z, size)    anything else that strikes the water or makes it swing (tail 1.6, the lunge's slam .8, a neck that rises .5)
 *   ophfx_wake(&fx, x, z, dx, dz, v)  every step while he swims just under the surface and may be seen: (dx, dz) his way, unit; v units a second
 *   ophfx_swell(&fx, x, z)         how high the water stands there now (units, about -3 to 30), to rock a floe by what is drawn
 *   The waves run up the wall and the platform by themselves and leave foam. None of it hurts and none of it touches Link.
 *   ophfx_busy(&fx)                a wave (or its strip), a star or the breath is still under way
 *   ophfx_stop(&fx)                all of it is gone at the next step
 * Hurting: ophfx_step returns what is dangerous at Link's place in this very step (OPHFX_WAVE, _JET, _STAR; 0: nothing). The actor's one
 * attack zone sits on the bone "hit" (manifest: {"bone": "hit", "radius": 70}); it stands 60 units from Link on the side the danger comes
 * from while there is danger, and far away otherwise: turn the zone on with your damage at the return value and off at 0.
 * OphFx must be static memory of the mod; it has no pointers in it. */
#pragma once
#include "wwhd_guest.h"
#include "wwhd/pose.h"
enum { OPHFX_WAVE = 1, OPHFX_JET = 2, OPHFX_STAR = 4 };
enum { OPHFX_MASK, OPHFX_CHEEK, OPHFX_HORN, OPHFX_RING, OPHFX_CHAIN, OPHFX_PIECES };
enum { FX_OLD = 31, FX_WATERS = 31, FX_BONES = 62, FX_RINGS = 6, FX_FOAMS = 8, FX_LAPS = 6, FX_CHEVS = 5, FX_BANDS = 4, FX_DROPS = 8, FX_WAVES = 16, FX_LINES = 8, FX_PUFFS = 14, FX_FROST = 11, FX_STARS = 5, FX_SPARKS = 10 };
typedef struct {
    u32 magic; wwhd_actor_handle h; u32 bone[FX_BONES], shown, t, hit_on;
    u32 lane, wave, lane_t; f32 ix, iz, ux, uz, s0, w;
    u32 stars; s32 star_t; f32 sx[FX_STARS], sy[FX_STARS], sz[FX_STARS], up[3][3]; s32 up_t[3];
    f32 px[FX_PUFFS][3], pv[FX_PUFFS][3]; s32 pt[FX_PUFFS]; u32 pn, jet_t;
    f32 fx[FX_FROST][3]; s32 ft[FX_FROST]; u32 fn;
    f32 kx[FX_SPARKS][3], kv[FX_SPARKS][3]; s32 kt[FX_SPARKS]; u32 kn;
    f32 dx[OPHFX_PIECES][3], dv[OPHFX_PIECES][3]; s32 dt[OPHFX_PIECES];
    struct { f32 x, z, r, size, hit; s32 t; u32 laps; } ring[FX_RINGS];            /* ring waves: t < 0 waits */
    struct { f32 x, z, r, a; s32 t, len; } foam[FX_FOAMS]; struct { f32 x, z, a, size; s32 t; } lap[FX_LAPS]; struct { f32 x, z, a, v; s32 t; } chev[FX_CHEVS]; struct { f32 x, z, size; s32 t; } drop[FX_DROPS];
    f32 bx, bz, bk, bh, hx, hz, hsize; f32 cx, cz, csize; s32 boil_t, hole_t, wake_t, crown_t; u32 rn, mn, ln, cn, dn, sea, tint;
    wwhd_bone_pose pose[FX_BONES];
} OphFx;
void ophfx_start(OphFx* f, wwhd_actor_handle h);
void ophfx_stop(OphFx* f);
u32 ophfx_busy(const OphFx* f);
void ophfx_lines(OphFx* f, const f32 blow[3], const f32 link[3]);
void ophfx_wave(OphFx* f);
void ophfx_star_up(OphFx* f, u32 lamp, const f32 from[3]);
void ophfx_stars(OphFx* f, u32 n);
void ophfx_jet(OphFx* f, const f32 mouth[3], const f32 dir[3]);
void ophfx_sparks(OphFx* f, const f32 at[3], u32 n, f32 up);
void ophfx_sea(OphFx* f, u32 round);
void ophfx_boil(OphFx* f, f32 x, f32 z, f32 k);
void ophfx_breach(OphFx* f, f32 x, f32 z, f32 size);
void ophfx_dive(OphFx* f, f32 x, f32 z, f32 size);
u32 ophfx_exit(wwhd_actor_handle ophion, f32 out[3]);      /* where his body goes through the water, the first place from the head back; 0: he is under, or all of him over it */
void ophfx_light(u32 on);       /* the colours the game gives its own splashes and water pillars (the room's light row has none for water): blue and white; ophfx_sea sets them every step, ophfx_stop gives
                                 * them back. Call ophfx_light(0) too when the room goes (with the room's light, mood_off) */
void ophfx_breach_of(OphFx* f, wwhd_actor_handle ophion, f32 size);
void ophfx_dive_of(OphFx* f, wwhd_actor_handle ophion, f32 size);
void ophfx_ring(OphFx* f, f32 x, f32 z, f32 size);
void ophfx_wake(OphFx* f, f32 x, f32 z, f32 dx, f32 dz, f32 v);
f32 ophfx_swell(const OphFx* f, f32 x, f32 z);
void ophfx_piece(OphFx* f, u32 which, const f32 m[12]);
u32 ophfx_step(OphFx* f, wwhd_actor_handle h, const f32* link);
