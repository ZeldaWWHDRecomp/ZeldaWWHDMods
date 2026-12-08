/* SPDX-License-Identifier: MPL-2.0
 * ophion_send.h: what the attacks send over the dais (included by ophion.c): the sounds, splashes and the damage for ophion_fx.c, which draws
 * the tail's wave, the falling stars, the breath's ice, sparks and the pieces of the mask and says when Link stands in one of them.
 * Half a heart each. */
#include "ophion_fx.h"
#define FX_DAMAGE 2u
static OphFx fx; static u32 fx_hurts, fx_wait, fx_count, fx_quiet = 1;
static void fx_create(wwhd_actor_handle h, void* d, u32 reason) { (void)d; (void)reason; wwhd_actor_set_collision(h, 5, 5, 0); wwhd_actor_hit_zones(h, 0); ophfx_start(&fx, h); fx_hurts = 0; }
static void hit_create(wwhd_actor_handle h, void* d, u32 reason) { (void)d; (void)reason; wwhd_actor_set_collision(h, 5, 5, 0); wwhd_actor_hit_zones(h, 0); wwhd_actor_attack_zones(h, 0, 0); fx_hurts = 0; }
static void hit_execute(wwhd_actor_handle h, void* d, f32 dt) { (void)h; (void)d; (void)dt; }
static void fx_execute(wwhd_actor_handle h, void* d, f32 dt) {
    static f32 lk[3]; int here = link_xyz(lk); u32 now, i; (void)d; (void)dt;
    if (fx_wait && --fx_wait == 0) ophfx_stars(&fx, fx_count);
    now = ophfx_step(&fx, h, here && lk[1] > WATER_Y + 110.0f ? lk : 0);
    /* what hurts is a zone of an actor of its own ("ophion_hit"), which stands on the side the danger comes from, deep under the floor (its zone is
     * 955 over it and 240 ahead): the game asks from which side the ACTOR stands when it decides whether the shield is in the way, and the effects'
     * own actor stands in the middle of the dais */
    { wwhd_actor_handle k = wwhd_actor_find("ophion_hit");
      if (k && now) {
        f32 x = lk[0] - (fx.pose[25].translation[0] + ARENA_X), z = lk[2] - (fx.pose[25].translation[2] + ARENA_Z), a = now & OPHFX_STAR ? 0 : arctan2(x, z), d = a * (180.0f / PI);
        wwhd_actor_set_position(k, lk[0] - 300.0f * sine(a), lk[1] - 900.0f, lk[2] - 300.0f * cosine(a)); wwhd_actor_set_rotation(k, 0, d < 0 ? d + 360.0f : d, 0);
      }
      if (k && (now != 0) != (fx_hurts != 0)) { if (!wwhd_actor_attack_zones(k, now ? 1 : 0, FX_DAMAGE) && now) wwhd_log("ophion: the effects' attack was refused"); if (!now) wwhd_actor_set_position(k, ARENA_X, 300.0f, ARENA_Z); if (now && rime_logging()) log_i("ophion: in danger (1 wave, 2 breath, 4 star)", (int)now); } }
    fx_hurts = now;
    for (i = 0; i < fx.stars; ++i) { s32 t = fx.star_t - 12 * (s32)i;
        if (t == 25) { f32 w[3] = {fx.sx[i], fx.sy[i] + 300.0f, fx.sz[i]}; snd(EV_STAR, w); };
        if (t == 45) { { f32 w[3] = {fx.sx[i], fx.sy[i], fx.sz[i]}; snd(EV_STARHIT, w); } shake(2); } }
    if (fx.wave && ((u32)(M.t * 30.0f) % 12) == 0) { f32 w = fx.w, s = fx.s0 + (f32)((s32)(fx.lane_t * 5 % 11) - 5) * 110.0f, x = fx.ix + fx.ux * w + fx.uz * s, z = fx.iz + fx.uz * w - fx.ux * s, r = sqrt_f((x - ARENA_X) * (x - ARENA_X) + (z - ARENA_Z) * (z - ARENA_Z)); if (s < fx.s0 - 90.0f || s > fx.s0 + 90.0f) splash(0x23, x, r < 340.0f ? 1500.0f : WATER_Y, z, 0.9f, 0, 2); }
}
static const wwhd_actor_behavior_v1 fx_behavior = {32, 1, 16, fx_create, fx_execute, 0, 0, 0};
static const wwhd_actor_behavior_v1 hit_behavior = {32, 1, 16, hit_create, hit_execute, 0, 0, 0};
static void fx_register(void) { if (!wwhd_actor_register("ophion_hit", &hit_behavior)) wwhd_log("ophion: the attack's actor is missing"); if (!wwhd_actor_register("ophion_fx", &fx_behavior)) wwhd_log("ophion: the effects' actor is missing"); }
static int fx_busy(void) { return fx_wait || ophfx_busy(&fx); }
static int fx_stars(void) { return fx_wait || fx.stars; }
static void fx_stop(void) { fx_wait = 0; if (fx.magic) ophfx_stop(&fx); }
static void star_up(u32 k, const f32 from[3]) { ophfx_star_up(&fx, k, from); splash(0x23, from[0], WATER_Y, from[2], 1.2f, 0, 2); snd(EV_LAMP, from); }
static void stars_go(u32 n) { fx_count = n; fx_wait = 34; }     /* the first mark 34 steps after the first lamp's shot */
/* pieces of the gold break off him; call it before dress() hides them */
static void debris_go(Eel* e, u32 round) {
    static const char* const bone[2][3] = {{"maskR", "hornR", "chainLa"}, {"mask", "ringO", 0}}; static const u8 what[2][3] = {{OPHFX_CHEEK, OPHFX_HORN, OPHFX_CHAIN}, {OPHFX_MASK, OPHFX_RING, 0}};
    static f32 m[12]; u32 k, r = round > 2; f32 w[3];
    for (k = 0; k < 3; ++k) if (bone[r][k] && wwhd_actor_bone_matrix(e->handle, wwhd_actor_bone(e->handle, bone[r][k]), m)) ophfx_piece(&fx, what[r][k], m);
    spot_of(PT_GEM, w); ophfx_sparks(&fx, w, 10, 14.0f);
}
