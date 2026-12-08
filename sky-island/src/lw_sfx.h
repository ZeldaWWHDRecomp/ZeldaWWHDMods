/* SPDX-License-Identifier: MPL-2.0
 * lw_sfx.h: the Lampwarden's sounds: the game's own, started at run time by their ids (nothing of them is in the package; the user's wish of 3 December).
 * All of them were measured to sound in this stage (slice-f run sndprobe1). Voices are a Wizzrobe's in round 1, a ReDead's and a Poe's in round 2.
 * Included by lampwarden.c before lw_fight.h. */
enum { LWS_HUM, LWS_LAUGH, LWS_CHUCKLE, LWS_W_CAST, LWS_W_SWEEP, LWS_W_SLAM, LWS_W_DIVE, LWS_FLY, LWS_SWING, LWS_STROKE, LWS_CLANG, LWS_HATFALL, LWS_HATSPLASH, LWS_THUD, LWS_STRUCK, LWS_HURT, LWS_ROAR, LWS_DEATH, LWS_HEAVEN,
       LWS_LIGHT, LWS_OUT, LWS_ICE, LWS_ICE_SPLASH, LWS_LAMP, LWS_PUFF, LWS_LOST, LWS_N };
enum { P_HEAD, P_LANTERN, P_FOOT };
static const struct { u16 id, id2; u8 at; } lws[LWS_N] = {
    [LWS_HUM] = {0x5909, 0, P_HEAD},            /* JA_SE_CM_WZ_APPEAR */
    [LWS_LAUGH] = {0x48D6, 0, P_HEAD},          /* JA_SE_CV_WZ_LAUGH */
    [LWS_CHUCKLE] = {0x48D6, 0, P_HEAD},
    [LWS_W_CAST] = {0x590D, 0, P_LANTERN},      /* JA_SE_CM_WZ_PRE_SUMMONBALL: the light gathers */
    [LWS_W_SWEEP] = {0x48D8, 0, P_HEAD},        /* JA_SE_CV_WZ_NO_DAMAGE: short, scornful */
    [LWS_W_SLAM] = {0x493D, 0, P_HEAD},         /* JA_SE_CV_PG_EBALL_FIRE_L: a big cry, he raises the pole */
    [LWS_W_DIVE] = {0x590B, 0x48F1, P_HEAD},    /* JA_SE_CM_WZ_ST_SUMMONBALL, JA_SE_CV_PW_RUN: a flame swells */
    [LWS_FLY] = {0x590A, 0, P_LANTERN},         /* JA_SE_CM_WZ_ST_FIREBALL */
    [LWS_SWING] = {0x5951, 0, P_FOOT},          /* JA_SE_CM_PG_SWING_L */
    [LWS_STROKE] = {0x692C, 0x692B, P_FOOT},    /* JA_SE_OBJ_BREAK_ROCK, _STONE */
    [LWS_CLANG] = {0x281D, 0, P_FOOT},          /* JA_SE_LK_ROPE_HOOK_METAL: on the shield */
    [LWS_HATFALL] = {0x6972, 0, P_HEAD},        /* JA_SE_OBJ_LNK_SHIELD_FALL: the snuffer flies off */
    [LWS_HATSPLASH] = {0x691A, 0, P_HEAD},      /* JA_SE_OBJ_FALL_WATER_L */
    [LWS_THUD] = {0x6929, 0, P_HEAD},           /* JA_SE_OBJ_PUT_STONE: he falls on the bank */
    [LWS_STRUCK] = {0x6972, 0x48D4, P_LANTERN}, /* the lantern hit: metal, and JA_SE_CV_RD_DAMAGE */
    [LWS_HURT] = {0x48D4, 0, P_HEAD},
    [LWS_ROAR] = {0x48D3, 0, P_HEAD},           /* JA_SE_CV_RD_SCREAM */
    [LWS_DEATH] = {0x48D5, 0, P_HEAD},          /* JA_SE_CV_RD_DIE */
    [LWS_HEAVEN] = {0x5934, 0, P_HEAD},         /* JA_SE_CM_PW_GO_HEAVEN: the three lights leave him */
    [LWS_LIGHT] = {0x6902, 0, P_HEAD},          /* JA_SE_OBJ_TORCH_IGNITION */
    [LWS_OUT] = {0x6904, 0x69DE, P_HEAD},       /* JA_SE_OBJ_TORCH_OFF, _MINI_ICE_BREAK: a flame goes blue (the ice arrow's was 10 dB over the music) */
    [LWS_ICE] = {0x69DD, 0, P_HEAD},            /* JA_SE_OBJ_MINI_ICE (JA_SE_LK_FREEZE was 10 dB over the music) */
    [LWS_ICE_SPLASH] = {0x6918, 0x69DE, P_HEAD},/* JA_SE_OBJ_FALL_WATER_S, _MINI_ICE_BREAK */
    [LWS_LAMP] = {0x69A9, 0, P_HEAD},           /* JA_SE_OBJ_SAGE_GATE_LIGHT: the Great Lamp */
    [LWS_PUFF] = {0x5930, 0, P_HEAD},           /* JA_SE_CM_PW_BECOME_CLEAR: the mist rises */
    [LWS_LOST] = {0x5932, 0, P_HEAD},           /* the Boomerang lost in it */
};
#define SE_PIYO 0x50BC       /* JA_SE_CM_MD_PIYO: dizzy; held */
#define SE_SCRAPE 0x205C     /* JA_SE_LK_SLIP_SUS_STONE; held */
WWHD_GAME_FUNC(0x025E1A40, void, lw_se_start, (u32 id, f32* pos, u32 arg, s32 reverb));
WWHD_GAME_FUNC(0x02520540, s32, lw_reverb, (s32 room));
static void se_at(u32 id, const f32 p[3], u32 arg) {   /* the game keeps the place: static memory, 16 in turn */
    static f32 at[16][3]; static u32 n; f32* q = at[n++ & 15]; q[0] = p[0]; q[1] = p[1]; q[2] = p[2]; lw_se_start(id, q, arg, lw_reverb(ROOM));
}
static void se_hold(u32 id, const f32 p[3]) {          /* a held sound: every step, always the same place in memory */
    static f32 at[2][3]; f32* q = at[id == SE_PIYO]; q[0] = p[0]; q[1] = p[1]; q[2] = p[2]; lw_se_start(id, q, 0, lw_reverb(ROOM));
}
static void sfx_at(int s, const f32 p[3]) { se_at(lws[s].id, p, 0); if (lws[s].id2) se_at(lws[s].id2, p, 0); }
