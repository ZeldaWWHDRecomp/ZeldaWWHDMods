/* SPDX-License-Identifier: MPL-2.0
 * ophion_mood.h: what R7 does around the fight (included by ophion.c). Looks and warnings only: no attack, health or timing.
 *   look     the game's own light functions, as the Lampwarden's room: fog distance and colour, the room's and the actors'
 *            light, the drifting haze; a look per round, one while he is frozen, one when he is beaten. Given back on leaving.
 *   surface  rings on the water over the swimming serpent; before a breach the water boils for WARN_S at the place where his
 *            head will come, with a sound; a water column when he breaks through and when he falls back.
 *   lights   a pool of light round every lantern that burns. */
typedef struct { f32 fog0, fog1, fog[3], bg[3], act[3], haze; } Look;
static const Look LOOK_P1     = { 100.0f, 3000.0f, {-18, -4, 14}, {-8, -4, 6}, {0, 4, 14}, 10};
static const Look LOOK_P2     = {  50.0f, 2300.0f, {-14, 2, 26}, {-26, -18, -4}, {-12, -8, 8}, 26};
static const Look LOOK_P3     = { 100.0f, 2700.0f, {-24, -20, -18}, {-30, -28, -20}, {-14, -12, 4}, 12};
static const Look LOOK_FROZEN = { 300.0f, 4200.0f, {4, 18, 34}, {10, 22, 34}, {6, 12, 20}, 8};
static const Look LOOK_WON    = {1500.0f, 9000.0f, {14, 12, 10}, {30, 26, 14}, {14, 16, 18}, 0};
typedef struct { f32 pos[3]; s16 colour[4]; f32 power, fluct; s32 index; f32 hd; } PointLight;   /* the game's LIGHT_INFLUENCE, 0x24 bytes */
static struct { Look now; PointLight pl[LANTERNS + 1]; u32 lit[LANTERNS + 1], on; f32 k, t, ring_t, boil_t; s32 haze; f32 at[3]; u32 burst; u32 say; f32 say_at[3]; } M;      /* say: a sound for ophion.c to make (1 the splash, 2 with the cry) */
/* dPa_control_c::set, all twelve arguments (the SDK's binding names eight) */
WWHD_GAME_FUNC(0x025A847C, u32, mood_particle, (u32 control, u32 group, u32 id, void* pos, void* angle, void* scale, u32 alpha, u32 callback, s32 setup, u32 prm, u32 env, u32 scale2d));
WWHD_GAME_INFO_MEMBER(0x5AB0);
static void splash(u32 id, f32 x, f32 y, f32 z, f32 size, int ripple, int frames) {
    static f32 p[3], s[3]; u32 play = (u32)wwhd_play_get(), c, e; if (!play) return;
    c = *(volatile u32*)(play + WWHD_GAME_INFO_OFFSET(0x5AB0)); if (!c) return;
    p[0] = x; p[1] = y; p[2] = z; s[0] = s[1] = s[2] = size;
    e = mood_particle(c, ripple ? 5 : 1, id, p, 0, s, 255, ripple ? (u32)&WWHD_GAME_DATA(0x1047B2E4, u8) : 0, -1, 0, 0, 0);
    if (e && frames) *(volatile s32*)(e + 0x5C) = frames;      /* the emitter ends by itself */
}
static void pool(int i, int on, f32 x, f32 y, f32 z, s32 r, s32 g, s32 b, f32 power) {
    PointLight* p = &M.pl[i];
    if (!on) { if (M.lit[i]) { u32 env = wwhd_dKy_getEnvlight(); if (env && p->index > 0 && *(volatile u32*)(env + 0x470 + 4 * (u32)(p->index - 1)) == (u32)p) wwhd_dKy_plight_cut((u32)p); M.lit[i] = 0; } return; }
    p->pos[0] = x; p->pos[1] = y; p->pos[2] = z; p->colour[0] = (s16)r; p->colour[1] = (s16)g; p->colour[2] = (s16)b; p->colour[3] = 0; p->power = power; p->fluct = 0;
    if (!M.lit[i]) { wwhd_dKy_plight_set((u32)p); M.lit[i] = 1; }
}
static void look_apply(void) {
    const Look* l = &M.now; f32 k = M.k;
    wwhd_dKy_fog_startendz_set(l->fog0, l->fog1, k);
    wwhd_dKy_addcol_fog_set((s32)l->fog[0], (s32)l->fog[1], (s32)l->fog[2], k);
    wwhd_dKy_bg_addcol_amb_set((s32)l->bg[0], (s32)l->bg[1], (s32)l->bg[2], k); wwhd_dKy_bg_addcol_dif_set((s32)l->bg[0], (s32)l->bg[1], (s32)l->bg[2], k);
    wwhd_dKy_actor_addcol_amb_set((s32)l->act[0], (s32)l->act[1], (s32)l->act[2], k); wwhd_dKy_actor_addcol_dif_set((s32)l->act[0], (s32)l->act[1], (s32)l->act[2], k);
}
static void haze(s32 want) {
    u32 env = wwhd_dKy_getEnvlight(); if (!env) return;
    if (M.haze != want && ((u32)(M.t * 30.0f) % 3) == 0) M.haze += M.haze < want ? 1 : -1;
    *(volatile u8*)(env + 0xA7D) = 2; *(volatile s32*)(env + 0xA80) = M.haze;
}
static void set_warn(f32 a, f32 r) { M.at[0] = ARENA_X + r * cosine(a); M.at[1] = WATER_Y; M.at[2] = ARENA_Z + r * sine(a); M.boil_t = 0; }
static void set_warn_keep(f32 a, f32 r) { M.at[0] = ARENA_X + r * cosine(a); M.at[2] = ARENA_Z + r * sine(a); }
static const s16 lantern_at[LANTERNS][2] = {{-1356, -4365}, {-3266, -4365}, {-3266, -6275}, {-1356, -6275}};
static void lantern_spot(int q, f32 w[3]) { w[0] = lantern_at[q & 3][0]; w[1] = 1640.0f; w[2] = lantern_at[q & 3][1]; }
static void warn_toward(f32 a, f32 r, f32 step) {
    f32 dx = ARENA_X + r * cosine(a) - M.at[0], dz = ARENA_Z + r * sine(a) - M.at[2], d = sqrt_f(dx * dx + dz * dz), x, z, rr;
    if (d < 1) return; if (step > d) step = d; x = M.at[0] + dx / d * step; z = M.at[2] + dz / d * step;
    rr = sqrt_f((x - ARENA_X) * (x - ARENA_X) + (z - ARENA_Z) * (z - ARENA_Z)); if (rr > 420.0f && rr < 1110.0f) { M.at[0] = x; M.at[2] = z; }
}
static void splash_at(const Eel* e, f32 size) { splash(0x23, at_x(e), WATER_Y, at_z(e), size, 0, 3); splash(0x3D, at_x(e), WATER_Y + 3.0f, at_z(e), size, 1, 0); }
void ophfx_light(u32 on);      /* ophion_fx.h */
static void mood_off(void) {   /* he left, or the room went */
    ophfx_light(0);
    int i; if (!M.on) return;
    for (i = 0; i <= LANTERNS; i++) pool(i, 0, 0, 0, 0, 0, 0, 0, 0);
    M.k = 0; look_apply(); { u32 env = wwhd_dKy_getEnvlight(); if (env) *(volatile s32*)(env + 0xA80) = 0; } M.haze = 0;
    M.on = 0; if (rime_logging()) wwhd_log("ophion: the room's light given back");
}
static void mood(const Eel* e, f32 dt) {
    const Look* to = e->done || (e->dying && e->clip_t > 1.0f) ? &LOOK_WON : e->frozen ? &LOOK_FROZEN : e->phase == 2 ? &LOOK_P2 : e->phase == 3 ? &LOOK_P3 : &LOOK_P1;
    f32 *a = (f32*)&M.now, *b = (f32*)to, rate = to == &LOOK_FROZEN ? 6.0f : to == &LOOK_WON ? 0.9f : 1.6f, f; int i;
    if (!M.on) { M.on = 1; M.k = 0; M.t = 0; M.now = *to; }
    M.t += dt; M.k += dt; if (M.k > 1) M.k = 1;
    f = dt * rate; if (f > 1) f = 1; for (i = 0; i < (int)(sizeof(Look) / sizeof(f32)); i++) a[i] += (b[i] - a[i]) * f;
    look_apply(); haze((s32)to->haze);
    for (i = 0; i < LANTERNS; i++) {
        pool(i, sw_on(SW_LANTERN0 + i) && !e->done, lantern_at[i][0], 1640.0f, lantern_at[i][1], 34, 25, 9, 900.0f);
    }
    { f32 w[3]; spot_of(PT_GEM, w); pool(LANTERNS, !e->done && !e->dying && (e->frozen || (e->clip == C_breach && frame_of(e) >= HEAD_UP0 && frame_of(e) <= B_FALL)), w[0], w[1] + 40.0f, w[2], 14, 24, 38, 420.0f); }
    if (e->dying && !e->done) {   /* the death: he thrashes in the surface, then goes down */
        M.boil_t -= dt; if (M.boil_t <= 0 && (e->clip == C_death_thrash || e->clip == C_death_pant || e->clip_t < 2.0f)) { f32 w[3]; int p = (int)(e->clip_t * 5.0f) % 4; spot_of(p == 0 ? PT_HEAD : PT_LAMP1 + p - 1, w); M.boil_t = 0.3f; splash(0x23, w[0], WATER_Y, w[2], 1.4f, 0, 2); splash(0x3D, w[0], WATER_Y + 3.0f, w[2], 1.8f, 1, 0); }
        if ((e->clip == C_death_thrash || e->clip == C_death_pant) && frame_of(e) >= 83 && M.burst < 9) { f32 w[3]; M.burst = 9; spot_of(PT_HEAD, w); w[1] = WATER_Y; wwhd_ky_water_pillar(w, 2.2f, 1.2f, 0); shake(4); }
    }
    if (e->done || e->dying) return;
    /* the surface: rings over him; where he will come up the water boils */
    M.ring_t += dt;
    if (!e->frozen && !e->up && e->clip == C_swim && e->awake < 2 && M.ring_t >= 4.0f) { M.ring_t = 0; splash(0x3D, at_x(e), WATER_Y + 3.0f, at_z(e), 1.0f, 1, 0); }
    if (e->clip == C_breach) {
        u32 fr = frame_of(e); f32 w[3]; spot_of(PT_HEAD, w); w[1] = WATER_Y;
        if (fr >= B_THROUGH && M.burst == 0) { M.burst = 1; M.say = 2; M.say_at[0] = w[0]; M.say_at[1] = w[1]; M.say_at[2] = w[2]; if (rime_logging()) { wwhd_log("ophion: he breaks the surface"); wwhd_log_int("  x", (int)w[0]); wwhd_log_int("  z", (int)w[2]); } }
        if (fr >= B_FALL && M.burst == 1) { M.burst = 2; shake(2); }
    } else M.burst = 0;
}
