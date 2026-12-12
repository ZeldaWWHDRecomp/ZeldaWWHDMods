/* SPDX-License-Identifier: MPL-2.0
 * ophion_light.h: round 3's light as the player sees it (included by ophion.c): a burning lantern turns its quarter golden (the water, the floor, the
 * wall), an unlit one has a mark like round 2's lamps, which grows while Link raises the Boomerang; a flare when one lights up. One actor
 * ("oph_light", boss/fx4/make_light.py or the model helper's) in the arena's middle at the water's height; every piece is a bone placed here. */
enum { LB_LIT = 0, LB_MARK = 12, LB_FLARE = 20, LB_COUNT = 21 };
static struct { wwhd_actor_handle h; u32 bone[LB_COUNT]; f32 lit[LANTERNS], mark[LANTERNS], star[LANTERNS], flare_t, fl[3], shown, faint; u32 was[LANTERNS], learned, froze; f32 gem, gs; u32 gq; } G;      /* learned: the player has lit one himself in this fight: the marks become faint */
static wwhd_bone_pose light_pose[LB_COUNT];
static void light_put(u32 i, f32 x, f32 y, f32 z, f32 scale) {
    wwhd_bone_pose* p = &light_pose[i]; p->bone = G.bone[i]; p->flags = WWHD_BONE_MOVE | WWHD_BONE_SCALE | WWHD_BONE_REPLACE | WWHD_BONE_ACTOR_SPACE; p->weight = 1; p->rotation[0] = p->rotation[1] = p->rotation[2] = 0; p->rotation[3] = 1;
    p->translation[0] = x - ARENA_X; p->translation[1] = y - WATER_Y; p->translation[2] = z - ARENA_Z; p->scale = scale;
}
static void light_create(wwhd_actor_handle h, void* d, u32 reason) {
    static const char* const part[3] = {"sea", "floor", "wall"}; static char n[12]; u32 q, k; (void)d; (void)reason; wwhd_actor_set_collision(h, 5, 5, 0); G.h = h; G.shown = 1;
    for (q = 0; q < LANTERNS; ++q) {
        for (k = 0; k < 3; ++k) { const char* s = part[k]; u32 i = 5; n[0] = 'l'; n[1] = 'i'; n[2] = 't'; n[3] = (char)('0' + q); n[4] = '_'; while (*s) n[i++] = *s++; n[i] = 0; G.bone[LB_LIT + 3 * q + k] = wwhd_actor_bone(h, n); }
        n[0] = 'm'; n[1] = 'a'; n[2] = 'r'; n[3] = 'k'; n[4] = (char)('0' + q); n[5] = 0; G.bone[LB_MARK + 2 * q] = wwhd_actor_bone(h, n); n[5] = '_'; n[6] = 's'; n[7] = 't'; n[8] = 'a'; n[9] = 'r'; n[10] = 0; G.bone[LB_MARK + 2 * q + 1] = wwhd_actor_bone(h, n);
    }
    G.bone[LB_FLARE] = wwhd_actor_bone(h, "flare");
}
static void light_flare(const f32 w[3]) { G.flare_t = 1; G.fl[0] = w[0]; G.fl[1] = w[1]; G.fl[2] = w[2]; }
static int quarter_of(f32 phi);
static void light_execute(wwhd_actor_handle h, void* d, f32 dt) {
    const Eel* e = live_eel; u32 q, k, on = e && e->phase == 3 && !e->dying && !e->done && link_in_arena(), any = 0; f32 t = M.t, beat = 0.5f + 0.5f * sine(t * 3.2f); (void)d;
    for (q = 0; q < LANTERNS; ++q) {
        f32 a = ((f32)q * 90.0f + 45.0f) * (PI / 180.0f), c = cosine(a), s = sine(a), burn = on && sw_on(SW_LANTERN0 + (s32)q) ? 1.0f : 0, scene = C.on && C.kind == SHOT_LANTERN, ask = on && !burn && !(scene > 0 && C.t < 4.1f) ? 1.0f : 0, aim = ask && (link_aiming() || scene > 0) ? 1.0f : 0, v;
        if (burn && !G.was[q]) { f32 w[3]; if (shown_q != q + 1) G.learned = 1; lantern_spot((int)q, w); light_flare(w); } G.was[q] = burn > 0;
        /* the scene's own lantern flickers before it goes out, and the dark comes back over the quarter */
        if (shown_q == q + 1 && shown_t > 5.2f && ((u32)(t * 30.0f) % 5) < 2) burn = 0.35f;
        G.lit[q] += (burn - G.lit[q]) * (burn ? 0.16f : 0.08f); G.mark[q] += (ask - G.mark[q]) * 0.12f; G.star[q] += (aim - G.star[q]) * 0.2f; if (G.lit[q] < 0.01f) G.lit[q] = 0; if (G.mark[q] < 0.01f) G.mark[q] = 0; if (G.star[q] < 0.01f) G.star[q] = 0;
        v = G.lit[q]; any |= v > 0 || G.mark[q] > 0;
        light_put(LB_LIT + 3 * q, ARENA_X + 1350.0f * c, WATER_Y, ARENA_Z + 1350.0f * s, v); light_put(LB_LIT + 3 * q + 1, ARENA_X + 1350.0f * c, WATER_Y + 140.0f, ARENA_Z + 1350.0f * s, v); light_put(LB_LIT + 3 * q + 2, ARENA_X + 1528.0f * c, WATER_Y + 280.0f, ARENA_Z + 1528.0f * s, v * (1 + 0.04f * sine(t * 9.0f + (f32)q)));
        light_put(LB_MARK + 2 * q, ARENA_X + 1320.0f * c, WATER_Y + 265.0f, ARENA_Z + 1320.0f * s, G.mark[q] * (0.9f + 0.1f * beat + 0.4f * G.star[q]) * (1 - 0.25f * G.faint)); light_put(LB_MARK + 2 * q + 1, ARENA_X + 1320.0f * c, WATER_Y + 265.0f, ARENA_Z + 1320.0f * s, 0);      /* (calmer: only the ring grows while he aims; the star is not used) */
    }
    /* rounds 1 and 2: the same mark on his gem while he hangs or is held and the Boomerang can freeze him there (and at his first breaches, until he has been
     * frozen once): what it means in round 3 is learned here. The gem itself is small and mostly behind his brow */
    {
        u32 want = e && link_in_arena() && e->phase < 3 && !e->dying && !e->done && !C.on && !e->frozen && (e->zones & 1) && (e->clip == C_caught || e->clip == C_hang || e->clip == C_pant || (e->clip == C_sweep && frame_of(e) >= S_CAUGHT + 4) || (e->clip == C_breach && !G.froze)); f32 w[3];
        if (e && e->frozen) G.froze = 1; if (want && !(G.gem > 0)) { spot_of(PT_GEM, w); G.gq = (u32)quarter_of(arctan2(w[2] - ARENA_Z, w[0] - ARENA_X)); }
        G.gem += ((want ? 1.0f : 0) - G.gem) * 0.25f; if (G.gem < 0.02f) G.gem = 0;
        if (G.gem > 0) { spot_of(PT_GEM, w); {      /* toward the camera, before his brow, and turned to it (the ring lies in the plane that faces the middle from its own quarter) */
            u32 b = (u32)wwhd_dCam_getBody(), n = LB_MARK + 2 * G.gq; f32 th = ((f32)G.gq * 90.0f + 45.0f) * (PI / 180.0f), ex = b ? *(volatile f32*)(b + 0x1C) : ARENA_X, ey = b ? *(volatile f32*)(b + 0x20) : 1800.0f, ez = b ? *(volatile f32*)(b + 0x24) : ARENA_Z, x = ex - w[0], y = ey - w[1], z = ez - w[2], q = sqrt_f(x * x + y * y + z * z) + 1.0f, tn;
            G.gs = e && (e->clip == C_caught || e->clip == C_sweep) ? 130.0f : 70.0f; light_put(n, w[0] + x / q * G.gs, w[1] + 8.0f + y / q * G.gs, w[2] + z / q * G.gs, G.gem * (0.62f + 0.12f * beat));
            tn = wrap(arctan2(x, z) - arctan2(-cosine(th), -sine(th))) * 0.5f; light_pose[n].rotation[1] = sine(tn); light_pose[n].rotation[3] = cosine(tn); any = 1; } }
    }
    G.faint += ((G.learned ? 1.0f : 0) - G.faint) * 0.05f; if (any) for (q = 0; q < LANTERNS; ++q) { static const char* const m[4] = {"mark0", "mark1", "mark2", "mark3"}; f32 b = 1 - 0.55f * G.faint; wwhd_actor_material_color(h, m[q], b, b, b); }
    if (G.flare_t > 0) { f32 k2 = 1 - G.flare_t; any = 1; light_put(LB_FLARE, G.fl[0], G.fl[1], G.fl[2], k2 < 0.4f ? k2 * 5.5f : 2.2f * (1 - (k2 - 0.4f) / 0.6f)); G.flare_t -= dt * 1.7f; } else light_put(LB_FLARE, ARENA_X, WATER_Y - 900.0f, ARENA_Z, 0);
    (void)k; if (any || G.shown) wwhd_actor_pose(h, light_pose, LB_COUNT); G.shown = any;
}
static const wwhd_actor_behavior_v1 light_behavior = {32, 1, 16, light_create, light_execute, 0, 0, 0};
