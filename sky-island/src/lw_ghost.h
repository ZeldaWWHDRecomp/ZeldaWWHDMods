/* SPDX-License-Identifier: MPL-2.0
 * lw_ghost.h: the Lampwarden vanishes and comes back (included by lw_fight.h): the eight hanging lamps one by one, the smoke thread, the new entrance, the target button's camera.
 * As the game's own ghosts do it (read in the decomp, 30 steps a second): the Wizzrobe fades in 32 steps with its sound at the new place and cannot be struck until it is whole, and is
 * a target from the first step of it; Phantom Ganon is away for 60 steps, comes back with a sound, also 2.7 m behind Link, and strikes 30 steps later at the earliest. Neither shows the
 * place beforehand: he does, with a lamp. */
#define FLICKER_N 30                 /* a lamp flickers this long before he unfolds under it */
#define GONE_SHORT 45                /* away this long at least, the flicker included */
#define SE_LAMP_OUT 0x6904           /* JA_SE_OBJ_TORCH_OFF */
#define SE_LAMP_ON 0x6902            /* JA_SE_OBJ_TORCH_IGNITION */
#define SE_VANISH 0x5930             /* JA_SE_CM_PW_BECOME_CLEAR */
#define SE_APPEAR 0x5909             /* JA_SE_CM_WZ_APPEAR */
#define SE_SCREAM 0x48D3             /* JA_SE_CV_RD_SCREAM: the ReDead's */
#define CRY_FADE 6                   /* steps; measured with level.py */
#define SE_SCREAM2 0x493D            /* JA_SE_CV_PG_EBALL_FIRE_L, under it: his own voice */
enum { LAMPS = 8 };
static int dark_flame(void); static void fell2(void); static void fall(void);
static const s16 LAMP_AT[LAMPS][2] = {{1420, -4420}, {1420, -5580}, {1900, -4420}, {1900, -5580}, {2360, -4420}, {2360, -5580}, {3060, -4340}, {3060, -5660}};   /* rooms_e.py HANG; the stars hang at y 50 */
static struct { f32 k[LAMPS], burst; u8 off[LAMPS], stay[LAMPS]; s16 flick[LAMPS]; } L;   /* k: how bright each one burns now, 0 .. 1 */
static void lamp_point(int i, f32 p[3]) { set3(p, (f32)LAMP_AT[i][0], 50.0f, (f32)LAMP_AT[i][1]); }
static void lamp_out(int i, int loud) {
    f32 p[3]; if (L.off[i]) return; L.off[i] = 1; L.flick[i] = 0; if (!loud) return; lamp_point(i, p); se_at(SE_LAMP_OUT, p, 0); fx_add(0, FX_DOTS, p[0], p[1] + 20.0f, p[2], 0.8f, 0, 0, 0);
}
static void lamp_on(int i, int loud) { f32 p[3]; if (!L.off[i]) return; L.off[i] = 0; if (loud) { lamp_point(i, p); se_at(SE_LAMP_ON, p, 0); } }
static void lamp_flicker(int i, int n) { L.off[i] = 0; L.stay[i] = 0; L.flick[i] = (s16)n; }
static void lamp_false(int i, int n) { lamp_flicker(i, n); L.stay[i] = 1; }   /* it only trembles, and burns on */
static void lamps_all(int on) { int i; for (i = 0; i < LAMPS; i++) { L.off[i] = (u8)!on; L.flick[i] = 0; } }
static void lamps_step(int lit) {    /* from atmosphere(), every step; lit: what the round says */
    int i; if (L.burst > 0) L.burst -= 0.05f;
    for (i = 0; i < LAMPS; i++) {
        f32 want = lit && !L.off[i] ? 1.0f : 0.0f;
        if (L.flick[i] > 0) {        /* in the dark round too: the dead lamp lights up for a moment */
            u32 b = (u32)L.flick[i]; want = (b * 7 >> 2 & 3) == 0 || b < 6 ? 0.08f : (b & 4) ? 1.6f : 0.4f; if ((b & 7) == 0) { f32 p[3]; lamp_point(i, p); se_at(b & 8 ? SE_LAMP_OUT : SE_LAMP_ON, p, 0); }
            if (--L.flick[i] == 0 && !L.stay[i]) lamp_out(i, 1); L.k[i] = want; continue;
        }
        L.k[i] += (want - L.k[i]) * (want > L.k[i] ? 0.2f : 0.45f); if (L.k[i] < 0.01f) L.k[i] = 0;
    }
}
static int lamp_near(f32 x, f32 z) { int i, b = 0; f32 m = 1e12f; for (i = 0; i < LAMPS; i++) { f32 dx = x - LAMP_AT[i][0], dz = z - LAMP_AT[i][1], d = dx * dx + dz * dz; if (d < m) { m = d; b = i; } } return b; }

/* ---- his scream: the ReDead's twice, a third lower and as it is, with Phantom Ganon's cry under it. A creature's voice has a slot of its own in the game (JAIZelBasic::mMonsSe:
 * whose it is, the sound); there its pitch and loudness are set (as Ophion's voice does it). It sounds as long as his face is open and falls away while it closes ---- */
WWHD_GAME_FUNC(0x025E1A7C, void, lw_voice, (u32 id, f32* pos, u32 pid, s32 reverb)); WWHD_GAME_FUNC(0x0280BD74, void, lw_sound_pitch, (u32 sound, f32 pitch, u32 frames, u32 index)); WWHD_GAME_FUNC(0x0280B68C, void, lw_sound_volume, (u32 sound, f32 volume, u32 frames, u32 index));
static u32 voice_of(u32 who) { u32 s = WWHD_GAME_DATA(0x101FFC78, u32), i; if (s) for (i = 0; i < 30; i++) if (*(volatile u32*)(s + 0x1FBC + 8 * i) == who + 0x4F60u) return *(volatile u32*)(s + 0x1FC0 + 8 * i); return 0; }
static void cry(u32 id, u32 who, const f32 q[3], f32 pitch) {
    static f32 at[4][3]; f32* p = at[who & 3]; u32 h; p[0] = q[0]; p[1] = q[1]; p[2] = q[2]; lw_voice(id, p, who + 0x4F60u, lw_reverb(ROOM)); h = voice_of(who);
    if (h) { lw_sound_pitch(h, pitch, 0, 0); lw_sound_volume(h, 1.0f, 0, 0); } else say_i("lampwarden: no sound for the voice", (int)id);
}
static void scream(const f32 p[3], int open_for) { cry(SE_SCREAM, 0, p, 0.8f); cry(SE_SCREAM, 1, p, 1.0f); cry(SE_SCREAM2, 2, p, 0.85f); W.cry_f = open_for; }
static void cry_step(void) { u32 k, h; if (W.cry_f > 0 && --W.cry_f == 0) for (k = 0; k < 3; k++) if ((h = voice_of(k)) != 0) lw_sound_volume(h, 0.0f, CRY_FADE, 0); }

/* ---- he himself ---- */
static void thread_at(f32 x, f32 y, f32 z) { W.thr = 0; W.thr_want = 1.0f; set3(W.thr_at, x, y + 150.0f, z); }   /* its foot 1.5 m over his origin: the point he shrinks to is at 2.6 m */
static void ghost_light(int on) { if (W.phase == 1) wwhd_actor_material_show(W.h, "light", (u32)on); else parts(0, 0, 1, on); }
static void lamp_relight(void) { int i; for (i = 0; i < LAMPS; i++) if (L.off[i]) lamp_on(i, 0); }   /* he is there: the lamp over him burns again */
static void ghost_flames_away(void) { int k; for (k = 0; k < 3; k++) if (W.fs[k] != F_AWAY) { fx(FX_DOTS, W.at[k][0], W.at[k][1] + 20.0f, W.at[k][2], 0.7f, 0); se_at(SE_LAMP_OUT, W.at[k], 0); flame_to(k, F_AWAY); } }
static void vanish(void) {
    f32 p[3]; attack(0); W.mist_on = 0; W.vz = W.vx = 0; om_away(1); to(S_VANISH); play(W.phase == 2 ? C_VANISH2 : C_VANISH, 4); at_point(LWP_HEAD, p); se_at(SE_VANISH, p, 0);
}
static void appear_at(f32 x, f32 z, f32 yaw) {
    f32 p[3]; W.gone = 0; W.hx = x; W.hz = z; W.yaw = W.face = yaw; W.vyaw = W.vz = W.vx = 0; W.slip_t = 0; if (W.phase == 2) set3(W.way, 0, 155.0f, -140.0f); else set3(W.way, 0, 0, 0);
    play(W.phase == 2 ? C_APPEAR2 : C_APPEAR, 0); ghost_light(0); om_away(0); set3(p, x, HALL_Y + 160.0f, z); se_at(SE_APPEAR, p, 0);
}
static void ghost_scale(void) {      /* a clip cannot scale: the last steps of the one and the first of the other are scaled here, on the root */
    static wwhd_bone_pose p; f32 k = 1; int f = W.cf;
    if (W.clip == C_VANISH) k = lw_scale_vanish[f < LWF_VANISH ? f : LWF_VANISH - 1]; if (W.clip == C_APPEAR) k = lw_scale_appear[f < LWF_APPEAR ? f : LWF_APPEAR - 1];
    if (W.clip == C_VANISH2) k = lw_scale_vanish2[f < LWF_VANISH2 ? f : LWF_VANISH2 - 1]; if (W.clip == C_APPEAR2) k = lw_scale_appear2[f < LWF_APPEAR2 ? f : LWF_APPEAR2 - 1];
    if (k < 0.001f) k = 0.001f; if (!W.rootb) W.rootb = wwhd_actor_bone(W.h, "root"); if (!W.rootb || k == W.root_s) return; W.root_s = k;
    p = (wwhd_bone_pose){.bone = W.rootb, .flags = k == 1.0f ? 0 : WWHD_BONE_SCALE, .weight = 1.0f, .rotation = {0, 0, 0, 1}, .scale = k}; wwhd_actor_pose(W.h, &p, 1);
}
static void ghost_steps(void) {      /* what the clips need besides: the light, the smoke */
    f32 p[3]; int two = W.clip == C_VANISH2;
    if ((W.clip == C_VANISH || two) && !W.gone) {
        if (W.cf == (two ? 11 : 17)) thread_at(W.x, W.y, W.z);
        if (W.cf == (two ? LW_VANISH2_DARK : LW_VANISH_DARK)) { ghost_light(0); at_point(two ? LWP_HEAD : LWP_LANTERN, p); se_at(SE_LAMP_OUT, p, 0); fx_add(0, FX_DOTS, p[0], p[1], p[2], 0.7f, 0, 0, 0); if (two) ghost_flames_away(); }
        if (W.cf >= (two ? LWF_VANISH2 : LWF_VANISH) - 1) { W.gone = 1; W.thr_want = 0; fx_add(0, FX_DOTS, W.x, W.y + 250.0f, W.z, 1.2f, 0, 0, 0); }
    }
    if ((W.clip == C_APPEAR || W.clip == C_APPEAR2) && W.cf == 4) W.thr_want = 0;
    if (W.clip == C_APPEAR && W.cf == LW_APPEAR_LIGHT) { ghost_light(1); at_point(LWP_LANTERN, p); se_at(SE_LAMP_ON, p, 0); }
    if (W.clip == C_APPEAR2 && W.cf == LW_APPEAR2_LIGHT) { ghost_light(1); at_point(LWP_HEAD, p); se_at(SE_LAMP_ON, p, 0); }
}

/* where he comes back. Round 1: one of six places in the hall or the channel; before or beside Link the first two times, then about every second time behind him; never near him, never
 * the same place twice running. Round 2: the next of the three rows */
static const s16 SPOT[7][2] = {{1520, -4640}, {1520, -5360}, {1930, -4600}, {1930, -5400}, {2300, -4640}, {2300, -5360}, {2700, 0}};
static f32 link_off(const f32 lk[3], f32 x, f32 z) { u32 l = link_actor(); f32 way = l ? (f32)*(volatile s16*)(l + 0x32A) * (360.0f / 65536.0f) : 180.0f, o = wrap180(yaw_to(lk[0], lk[2], x, z) - way); return o < 0 ? -o : o; }
static void next_place(const f32 lk[3], int here) {
    u32 i, r = wwhd_random() % 7u, pick = 0; f32 best = 1e9f; int behind = W.ghosts >= 2 && (wwhd_random() & 1); W.fright = 0;
    if (W.phase == 2) {
        int n = W.ghosts == 0 ? 0 : (W.row + 1 + (int)(wwhd_random() & 1)) % 3, t; f32 x, z, dx, dz;
        for (t = 0; t < 3; t++) { if (n == 0) W.split_z = clampf(here ? lk[2] : START_Z, CH_Z1 + 330.0f, CH_Z0 - 330.0f); row_home(n, &x, &z, &W.nface); dx = lk[0] - x; dz = lk[2] - z; if (!here || n == 0 || dx * dx + dz * dz > 420.0f * 420.0f) break; n = (n + 1) % 3; }   /* not on top of Link */
        W.nrow = n; W.nx = x; W.nz = z; W.lamp = n ? lamp_near(x, z) : z > -5000.0f ? 6 : 7; say_i("lampwarden: he comes back in row", n); return;
    }
    for (i = 0; i < 7; i++) {
        u32 k = (i + r) % 7u; f32 x = SPOT[k][0], z = k == 6 ? clampf(here ? lk[2] : START_Z, CH_Z1 + 200.0f, CH_Z0 - 200.0f) : SPOT[k][1], dx = x - lk[0], dz = z - lk[2], m = sqrt_f(dx * dx + dz * dz), off = here ? link_off(lk, x, z) : 0, bad = 0;
        if ((int)k == W.spot) bad += 4000.0f; if (here && m < 450.0f) bad += 8000.0f - m; if (m > 1150.0f) bad += 500.0f; if (W.ghosts < 2 && off > 100.0f) bad += 2000.0f; if (W.ghosts == 0) bad += off * 4.0f; if (behind && off < 120.0f) bad += 900.0f;
        if (bad < best) { best = bad; pick = k; W.nx = x; W.nz = z; W.fright = W.ghosts >= 2 && off > 120.0f && m < 800.0f; }
    }
    W.spot = (int)pick; W.lamp = lamp_near(W.nx, W.nz); say_i("lampwarden: he comes back at place", (int)pick); say_i("  with the short scream", W.fright);
}
static void gone(const f32 lk[3], int away) {
    f32 q[3]; W.gone = 1; W.repick = 0; W.nrow = 0; next_place(lk, link_here(q)); W.away = away; W.fake = -1;
    if ((W.phase == 2 ? W.ghosts > 1 : W.falls[1] > 0) && wwhd_random() % 100u < 35u) { do W.fake = (int)(wwhd_random() % 8u); while (W.fake == W.lamp); W.away += 30; say_i("lampwarden: a false flicker, lamp", W.fake); }
    to(S_GONE); say_i("  lamp", W.lamp);
}
int rime_boom_at(f32 p[3]);          /* mod.c: is Link's Boomerang in the air now, and where */
static void come(const f32 lk[3], int here) {
    W.hall = W.nx < EDGE_X; W.lift = W.hall && W.phase == 1 ? HALL_LIFT : 0; W.row = W.nrow; W.since = 0; W.ghosts++; to(S_APPEAR); appear_at(W.nx, W.nz, W.phase == 2 ? W.nface : here ? yaw_to(W.nx, W.nz, lk[0], lk[2]) : 270.0f);
}
static void wait_then_strike(int shortest) {   /* round 1, whole again: mostly he hides in his mist until he strikes (the Boomerang is lost in it), so who did not catch him unfolding has to get past one attack first. Not the first time */
    if (W.ghosts > 1 && wwhd_random() % 10u < 7u) { W.thin = 0; calm(1); W.misted = 1; W.calm = (shortest ? 24 : 36) + (int)(wwhd_random() % 25u); return; }
    calm(0); W.calm = shortest || wwhd_random() % 3u == 0 ? 10 : 28 + (int)(wwhd_random() % 25u);
}
static int boom_at_lamp(void) {
    f32 p[3], q[3], dx, dz; if (!rime_boom_at(q)) return 0; lamp_point(W.lamp, p); dx = q[0] - p[0]; dz = q[2] - p[2]; return dx * dx + dz * dz < 150.0f * 150.0f && q[1] - p[1] < 160.0f && q[1] - p[1] > -160.0f;
}
static void lamp_catch(void) {       /* the reward: the Boomerang at his lamp, while it flickers or while he still unfolds under it, brings him down out of the smoke */
    f32 p[3]; lamp_point(W.lamp, p); say("lampwarden: caught at the lamp"); fx(FX_STAR, p[0], p[1], p[2], 2.0f, 0); lamp_out(W.lamp, 1); W.thr_want = 0; ghost_light(1); place(); if (W.phase == 2) fell2(); else fall();
}
static void ghost_state(const f32 lk[3], int here) {
    f32 p[3], dx, dz; int k; ghost_steps();
    switch (W.state) {
    case S_VANISH: if (W.f >= (W.phase == 2 ? LWF_VANISH2 : LWF_VANISH)) gone(lk, W.phase == 2 ? 36 + (int)(wwhd_random() % 15u) : GONE_SHORT + (int)(wwhd_random() % 30u)); break;
    case S_GONE:
        W.gone = 1;
        if (W.fake >= 0 && W.f == W.away - FLICKER_N - 26) lamp_false(W.fake, 20);
        if (W.f == W.away - FLICKER_N) {
            dx = W.nx - lk[0]; dz = W.nz - lk[2]; if (here && dx * dx + dz * dz < 400.0f * 400.0f && W.repick < 2) { W.repick++; next_place(lk, here); }   /* Link has run there: somewhere else */
            lamp_flicker(W.lamp, FLICKER_N);
        }
        if (W.f == W.away - 6) { if (W.phase == 2) thread_at(W.nx - dir_x(W.nface) * 140.0f, HOVER_Y + 155.0f, W.nz - dir_z(W.nface) * 140.0f); else thread_at(W.nx, HOVER_Y + (W.nx < EDGE_X ? HALL_LIFT : 0), W.nz); }
        if (W.f > W.away - FLICKER_N + 2 && boom_at_lamp()) { come(lk, here); lamp_catch(); break; }
        if (W.f >= W.away) come(lk, here);
        break;
    case S_APPEAR:
        if (W.cf < 20 && boom_at_lamp()) { lamp_catch(); break; }
        if (W.phase == 2) {
            if (W.cf == LW_APPEAR2_LIGHT + 4) { ghost_light(0); for (k = 0; k < 3; k++) { at_point(LWP_FLAME1 + k, W.from[k]); flame_to(k, F_SENT); } sfx_play(LWS_FLY); }   /* he throws his three flames into the row at once */
            if (W.f >= LWF_APPEAR2) { to(S_DARK); play(C_DARK, 4); W.dives = W.falls[2] ? 3 : 2; W.gap = 30; W.dive_k = -1; lamp_relight(); }
            break;
        }
        if (W.f < LWF_APPEAR) break;
        lamp_relight(); if (W.fright) { W.fright = 0; to(S_FRIGHT); play(C_SCARE2, 3); break; }
        wait_then_strike(0); break;
    case S_FRIGHT:                     /* close behind Link: the short scream, as long as his face is open; it hurts nobody and says where he is */
        if (W.f == LW_SCARE2_OPEN) { at_point(LWP_HEAD, p); scream(p, LW_SCARE2_CLOSE - LW_SCARE2_OPEN); shake(4); }
        if (W.f >= LWF_SCARE2) wait_then_strike(1);
        break;
    }
}

/* ---- Link in the entrance: out of the door's way, where the last picture needs him (Ophion's link_put; the HD game keeps his place once more and puts it back) ---- */
static f32 put_at[3]; static s16 put_turn; static u32 put_on;
static void link_put(void) {
    u32 l = link_actor(), i; if (!l) return;
    for (i = 0; i < 3; i++) { *(volatile f32*)(l + 0x314 + 4 * i) = put_at[i]; *(volatile f32*)(l + 0x300 + 4 * i) = put_at[i]; *(volatile f32*)(0x1046CD48 + 4 * i) = put_at[i]; }
    *(volatile s16*)(l + 0x322) = put_turn; *(volatile s16*)(l + 0x32A) = put_turn; *(volatile s16*)(l + 0x6926) = put_turn; *(volatile s16*)0x1046CD12 = put_turn; *(volatile s16*)0x1046CD0A = put_turn;
}
static void link_stage(f32 x, f32 z, f32 yaw) { set3(put_at, x, HALL_Y, z); put_turn = (s16)(s32)(yaw * (65536.0f / 360.0f)); put_on = 1; link_put(); }
static void link_stay(const f32 lk[3]) { f32 x = lk[0] - put_at[0], z = lk[2] - put_at[2]; if (put_on && (x * x + z * z > 1.0f || lk[1] < HALL_Y - 12.0f)) link_put(); }

/* ---- the entrance: it teaches the trick with the fight's own signs, then frightens ---- */
#define EN_LINK_X 1700.0f
#define EN_LINK_Z (-4420.0f)
#define EN_YAW 125.0f                /* Link looks across the hall to the channel and the Great Lamp */
#define EN_1 74                      /* he unfolds far away, under lamp 5 */
#define EN_1X 2300.0f
#define EN_1Z (-5330.0f)
#define EN_2 174                     /* and nearer, under lamp 4, from the side */
#define EN_2X 2280.0f
#define EN_2Z (-4600.0f)
#define EN_DARK 238
#define EN_SCARE 266                 /* his face is closed at 300; the music's blow comes with the card at 308: a short breath between them */
#define EN_CARD 308                  /* the name card, 3.2 s */
#define EN_AWAY 404
#define EN_END 434
#define EN_D 170.0f                  /* so far before Link he stands when he screams */
static f32 mix(f32 a, f32 b, f32 u) { return a + (b - a) * u; }
static void entrance_step(const f32 lk[3]) {
    f32 eye[3], at[3], p[3], dx = sine(rad(EN_YAW)), dz = sine(rad(EN_YAW) + PI / 2), u; int f = W.f, i;
    if (f == 1) { lamps_all(1); W.gone = 1; link_stage(EN_LINK_X, EN_LINK_Z, EN_YAW); } link_stay(lk);
    if (f == 24) lamp_out(1, 1); if (f == 36) lamp_out(3, 1); if (f == 44) lamp_flicker(5, FLICKER_N);
    if (f == EN_1 - 6) thread_at(EN_1X, HOVER_Y, EN_1Z); if (f == EN_2 - 6) thread_at(EN_2X, HOVER_Y, EN_2Z);
    if (f == EN_1) appear_at(EN_1X, EN_1Z, yaw_to(EN_1X, EN_1Z, put_at[0], put_at[2]));
    if (f == EN_1 + LWF_APPEAR + 9) { play(C_VANISH, 4); at_point(LWP_HEAD, p); se_at(SE_VANISH, p, 0); }
    if (f == EN_2 - FLICKER_N) lamp_flicker(4, FLICKER_N);
    if (f == EN_2) appear_at(EN_2X, EN_2Z, yaw_to(EN_2X, EN_2Z, put_at[0], put_at[2]));
    if (f == EN_2 + LWF_APPEAR + 2) { play(C_VANISH, 4); at_point(LWP_HEAD, p); se_at(SE_VANISH, p, 0); }
    if (f == EN_DARK + 4) lamp_out(2, 1); if (f == EN_DARK + 9) lamp_out(0, 1); if (f == EN_DARK + 13) { lamp_out(6, 1); lamp_out(7, 0); }
    if (f == EN_SCARE) {
        W.gone = 0; W.lift = -65.0f; W.hx = put_at[0] + dx * EN_D; W.hz = put_at[2] + dz * EN_D; W.yaw = EN_YAW + 180.0f; W.vyaw = 0; W.slip_t = 0; set3(W.way, 0, 0, 0); play(C_SCARE, 0); ghost_light(1);
        set3(p, put_at[0] + dx * 40.0f, HALL_Y + 130.0f, put_at[2] + dz * 40.0f); scream(p, LW_SCARE_CLOSE); W.flinch = 1; shake(8); say_i("lampwarden: the scream; step", (int)wwhd_logic_step());
        for (i = 0; i < LAMPS; i++) lamp_on(i, 0); L.burst = 1.0f;
    }
    if (f == EN_SCARE + LWF_SCARE) play(C_LAUGH, 6); if (f == EN_SCARE + LWF_SCARE + 10) sfx_play(LWS_LAUGH); if (f == EN_SCARE + LWF_SCARE + LWF_LAUGH) play(C_IDLE, 8);
    if (f == EN_CARD) W.card_f = 1;
    if (f == EN_AWAY) { om_away(1); play(C_VANISH, 4); at_point(LWP_HEAD, p); se_at(SE_VANISH, p, 0); }
    /* the camera: 1 behind Link, along the lamps; 2 close on the far one; 3 the side; 4 Link's face in the dark; 5 over his shoulder */
    if (f < EN_1 + 6) {
        f32 v = soft((f32)f / 44.0f); u = soft((f32)(f - 26) / 34.0f);   /* past Link, up to the lamps; from the first that goes out to the one that flickers */
        set3(eye, put_at[0] - 40.0f + 170.0f * v, HALL_Y + 165.0f + 85.0f * v, put_at[2] + 260.0f - 800.0f * v); set3(at, mix(LAMP_AT[1][0] + 130.0f, LAMP_AT[5][0] - 60.0f, u), HALL_Y + 330.0f - 130.0f * soft((f32)(f - 56) / 20.0f), -5580.0f); cam(eye, at, 48.0f);
    } else if (f < EN_2 - FLICKER_N - 2) {
        u = soft((f32)(f - EN_1 - 6) / 60.0f); set3(eye, EN_1X - 400.0f - 40.0f * (1 - u), HALL_Y + 110.0f, EN_1Z + 420.0f + 40.0f * (1 - u)); set3(at, EN_1X, HALL_Y + 170.0f, EN_1Z); cam(eye, at, 48.0f);
    } else if (f < EN_DARK) {
        u = soft((f32)(f - EN_2) / 50.0f); set3(eye, put_at[0] - 230.0f + 60.0f * u, HALL_Y + 150.0f, put_at[2] + 70.0f); set3(at, EN_2X - 60.0f, HALL_Y + 235.0f, EN_2Z); cam(eye, at, 44.0f);
    } else if (f < EN_SCARE - 8) {
        u = (f32)(f - EN_DARK) / 30.0f; set3(eye, put_at[0] + dx * (190.0f - 25.0f * u) + dz * 50.0f, HALL_Y + 95.0f, put_at[2] + dz * (190.0f - 25.0f * u) - dx * 50.0f); set3(at, put_at[0], HALL_Y + 85.0f, put_at[2]); cam(eye, at, 45.0f);
    } else {
        f32 s = f >= EN_SCARE && f < EN_SCARE + LW_SCARE_SHUT ? clampf((f32)(EN_SCARE + LW_SCARE_SHUT - f) / 14.0f, 0, 1) : 0, b = f >= EN_SCARE ? soft((f32)(f - EN_SCARE) / 5.0f) : 0;   /* the shake: as long as his face is open, it dies away while it closes */
        set3(eye, put_at[0] - dx * (105.0f + 30.0f * b) + dz * 62.0f + 14.0f * s * sine((f32)f * 2.9f), HALL_Y + 92.0f + 16.0f * s * sine((f32)f * 3.7f), put_at[2] - dz * (105.0f + 30.0f * b) - dx * 62.0f + 14.0f * s * sine((f32)f * 2.3f));
        set3(at, put_at[0] + dx * EN_D, HALL_Y + 222.0f + 14.0f * s * sine((f32)f * 3.1f), put_at[2] + dz * EN_D); cam(eye, at, 60.0f);
    }
}
WWHD_GAME_FUNC(0x025151BC, s32, lw_cam_reset, (u32 body, f32* center, f32* eye, f32 fovy, s32 bank));
static void entrance_over(const f32 lk[3]) {   /* the camera goes on behind Link, looking where he looks, not where it was before */
    static f32 c[3], e[3]; u32 b = (u32)wwhd_dCam_getBody(); f32 dx = dir_x(EN_YAW), dz = dir_z(EN_YAW); put_on = 0; W.lift = 0; lamps_all(1); L.burst = 0; cam_back(); if (!b) return;
    set3(c, lk[0], HALL_Y + 110.0f, lk[2]); set3(e, lk[0] - dx * 420.0f, HALL_Y + 210.0f, lk[2] - dz * 420.0f); if (e[0] < 1180.0f) e[0] = 1180.0f; if (e[2] > -4110.0f) e[2] = -4110.0f; lw_cam_reset(b, c, e, 50.0f, 0);
}
/* Link flinches: the game's own little slide back behind the shield, half a metre (procGuardSlip), from his own step */
static void flinch_step(void) {
    u32 l = link_actor(); if (!W.flinch || !l || W.state != S_ENTER) { W.flinch = 0; return; }
    if (W.flinch == 1) { wwhd_daPy_lk_c__procGuardSlip_init((void*)l); *(volatile s16*)(l + 0x322) = (s16)(put_turn + 0x8000); }
    if (W.flinch < 12) { put_at[0] -= dir_x(EN_YAW) * 4.0f; put_at[2] -= dir_z(EN_YAW) * 4.0f; W.flinch++; } else W.flinch = 0;
}

/* ---- the target button's camera looks down on Link and cuts off who is tall: while he is the target the picture is tilted up, and widened if it must be, so that his head and Link's
 * feet are in it ---- */
/* He comes after Link, so he can be where the camera is: then the picture was full of his robe (film ghost1, 0.7 s). The eye comes forward along its line to before him, quickly, and goes back slowly */
static void clear_camera(void) {
    static f32 s = 1.0f; u32 b = (u32)wwhd_dCam_getBody(); volatile f32 *c, *e; f32 dx, dz, ox, oz, A, B, C, D, t, want = 1.0f, R = 150.0f, lk[3]; int i; if (!b) return;
    if (cam_on || W.gone || W.state == S_WAIT || W.state == S_DONE || wwhd_logic_step() > cam_step + 2 || !link_here(lk)) { s = 1.0f; return; }
    c = (volatile f32*)(b + 0x10); e = (volatile f32*)(b + 0x1C); dx = e[0] - c[0]; dz = e[2] - c[2]; ox = c[0] - W.x; oz = c[2] - W.z; A = dx * dx + dz * dz; B = ox * dx + oz * dz; C = ox * ox + oz * oz - R * R; D = B * B - A * C;
    if (W.state >= S_FALL && W.state <= S_RISE) D = 0; if (W.state >= S_FALL2 && W.state <= S_RISE2) D = 0;   /* not while he lies there: that came too close to Link's face (camA) */
    if (A > 100.0f && C > 0 && B < 0 && D > 0) { t = (-B - sqrt_f(D)) / A; if (t < 1.0f) { f32 y = c[1] + (e[1] - c[1]) * t; if (y < W.y + 330.0f) want = t; } }   /* the line from what it looks at to the eye goes into him */
    if (want < 0.4f) want = 0.4f; s += (want - s) * (want < s ? 0.5f : 0.06f); if (want < s && s - want > 0.15f) s = want + 0.15f; if (s > 0.995f) return;
    for (i = 0; i < 3; i++) e[i] = c[i] + (e[i] - c[i]) * s;
}
static f32 up_angle(f32 dy, f32 d) { return wrap180(yaw_to(0, 0, dy, d)); }
static void lock_camera(void) {
    static f32 k; u32 b = (u32)wwhd_dCam_getBody(); volatile f32 *c, *e; f32 p[3], lk[3], dx, dz, d, r, now, half, head, feet, want, dh, df; int on; if (!b) return;
    if (!W.adr || cam_on || W.gone || wwhd_logic_step() > cam_step + 2 || !link_here(lk)) { k = 0; return; }
    on = *(volatile u32*)(b + 0x12C) == W.adr && dark_flame() < 0; k += ((on ? 1.0f : 0) - k) * 0.12f; if (k < 0.01f) return;
    c = (volatile f32*)(b + 0x10); e = (volatile f32*)(b + 0x1C); dx = c[0] - e[0]; dz = c[2] - e[2]; d = sqrt_f(dx * dx + dz * dz); if (d < 20.0f) return; r = sqrt_f(d * d + (c[1] - e[1]) * (c[1] - e[1])); now = up_angle(c[1] - e[1], d); half = *(volatile f32*)(b + 0x38) * 0.5f;
    at_point(LWP_HEAD, p); p[1] += W.phase == 1 ? 95.0f : 50.0f; dh = ((p[0] - e[0]) * dx + (p[2] - e[2]) * dz) / d; df = ((lk[0] - e[0]) * dx + (lk[2] - e[2]) * dz) / d; if (dh < 60.0f || df < 60.0f) return;
    head = up_angle(p[1] - e[1], dh); feet = up_angle(lk[1] - e[1], df); if (head <= now + 0.80f * half) return;
    if (feet < head - 1.75f * half) { f32 h2 = (head - feet) / 1.75f; half = h2 > half + 9.0f ? half + 9.0f : h2; }
    want = now + (head - 0.80f * half - now) * k; *(volatile f32*)(b + 0x38) += (half * 2.0f - *(volatile f32*)(b + 0x38)) * k; { f32 s = sine(rad(want)), q = sine(rad(want) + PI / 2); c[0] = e[0] + dx / d * r * q; c[2] = e[2] + dz / d * r * q; c[1] = e[1] + r * s; }
}
WWHD_HOOK(0x024F8430, rime_lw_camera, (void* camera)) { (void)camera; clear_camera(); lock_camera(); }   /* camera_execute's store(): what the camera has worked out goes into the view */
