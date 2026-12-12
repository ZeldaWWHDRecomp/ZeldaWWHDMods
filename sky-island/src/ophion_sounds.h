/* SPDX-License-Identifier: MPL-2.0
 * ophion_sounds.h: which of the game's own sounds goes with what he does (included by ophion.c). Played by the player's own game at run time
 * (ophion_look.h: se, voice); nothing of them is in the package. Ids and names: the game's JA_SE list. Ids without 0x0800 sound as long as they
 * are asked for every step (snd_on). Our own synthesized sounds (ophion_sfx.h) stay only where `own` says so: nothing of the game fits. */
enum { EV_BOIL, EV_BURST, EV_DIVE, EV_RISE, EV_ROAR, EV_WINDUP, EV_STRIKE, EV_SLAM, EV_FREEZE, EV_CRACK, EV_FREE, EV_HURT, EV_HURT_BIG, EV_DEATH, EV_SHY, EV_RATTLE, EV_SWING, EV_CAUGHT,
       EV_GOLD, EV_LIGHT, EV_LAMP, EV_STAR, EV_STARHIT, EV_WAVE, EV_INHALE, EV_BREATH, EV_GEMDIES, EV_OUT, EV_COUNT };
typedef struct { u16 id, with; s8 own; } Snd;      /* with: a second one in the same step; own: our sound as well (-1: none) */
static const Snd snd_of[EV_COUNT] = {
    [EV_BOIL] = {0x701F, 0, -1},               /* ATM_WATER_GATE, rushing water (the Forsaken Fortress' bubbling isn't loaded here) */
    [EV_BURST] = {0x782E, 0x691A, -1},         /* CM_DK_WATER_COLUMN (the Helmaroc King's column of water), OBJ_FALL_WATER_L */
    [EV_DIVE] = {0x691A, 0, -1},               /* OBJ_FALL_WATER_L */
    [EV_RISE] = {0x58F8, 0, -1},               /* OBJ_SVINE_OUT_WATER */
    [EV_ROAR] = {0x48DC, 0, -1},               /* CV_BWD_GO_UNDER_G, Molgera's long cry (2 s; his other cries are short) */
    [EV_WINDUP] = {0x48DB, 0, -1},             /* CV_BWD_FLYING, short */
    [EV_STRIKE] = {0x48E0, 0, -1},             /* CV_BWD_ATTACK */
    [EV_SLAM] = {0x5911, 0x5975, -1},          /* CM_BWD_MOUTH_CLOSE_1, CM_BGN_D_FALL: a huge body falls */
    [EV_FREEZE] = {0x2878, 0, -1},             /* LK_FREEZE, the ice arrow's */
    [EV_CRACK] = {0x69DD, 0, -1},              /* OBJ_MINI_ICE */
    [EV_FREE] = {0x69DE, 0x48E0, -1},          /* OBJ_MINI_ICE_BREAK, CV_BWD_ATTACK */
    [EV_HURT] = {0x48DF, 0, -1},               /* CV_BWD_DAMAGE_L */
    [EV_HURT_BIG] = {0x48E1, 0, -1},           /* CV_BWD_LAST_HIT */
    [EV_DEATH] = {0x48E2, 0, -1},              /* CV_BWD_DIE */
    [EV_SHY] = {0x48E5, 0, -1},                /* CV_BWD_C_DAMAGE, the young Molgera's */
    [EV_RATTLE] = {0x2839, 0, -1},             /* LK_HIT_SBRIDGE_CHAIN */
    [EV_SWING] = {0x48E0, 0x5872, -1},         /* CV_BWD_ATTACK, CM_DK_ATTACK */
    [EV_CAUGHT] = {0x6948, 0x2839, -1},        /* OBJ_DOOR_CHAIN_OPEN, LK_HIT_SBRIDGE_CHAIN */
    [EV_GOLD] = {0x5983, 0, -1},               /* CM_BGN_M_BRK_ORB, Puppet Ganon's jewel breaks (the Helmaroc King's mask isn't loaded here) */
    [EV_LIGHT] = {0x0806, 0x6902, -1},         /* READ_RIDDLE_1, the puzzle chime; OBJ_TORCH_IGNITION */
    [EV_LAMP] = {0x69DA, 0, SFX_STARHIT},
    [EV_STAR] = {0, 0, SFX_STAR},
    [EV_STARHIT] = {0x692B, 0, SFX_STARHIT},   /* OBJ_BREAK_STONE */
    [EV_WAVE] = {0x5974, 0, SFX_WAVE},         /* CM_BGN_D_FALL_WATER */
    [EV_INHALE] = {0x5916, 0, SFX_INHALE},     /* CM_BWD_HEAD_BACK_1 */
    [EV_BREATH] = {0x61CC, 0, -1},             /* OBJ_ICEBERG_BREATH */
    [EV_OUT] = {0x6904, 0, SFX_ICE},           /* OBJ_TORCH_OFF, very quiet here: our ice with it */
    [EV_GEMDIES] = {0x5983, 0, SFX_GEM},
};
/* Molgera's and the other bosses' sounds lie in banks that only their own rooms load (rime_banks.h). Asked for as long as Ophion lives, also while Link
 * is still before the door. Until they are there, or if they never come, our own sound plays instead (`alt`) */
static const u8 voice_banks[] = {20, 42};
static void want_banks(void) { u32 i; for (i = 0; i < sizeof voice_banks; ++i) bank_want(voice_banks[i], 1); }
static u32 banks_here(void) { u32 i; for (i = 0; i < sizeof voice_banks; ++i) if (!bank_ready(voice_banks[i])) return 0; return 1; }
static const u8 alt[EV_COUNT] = {[EV_ROAR] = SFX_ROAR + 1, [EV_WINDUP] = SFX_WINDUP + 1, [EV_STRIKE] = SFX_STRIKE + 1, [EV_SWING] = SFX_STRIKE + 1, [EV_HURT] = SFX_SHY + 1, [EV_HURT_BIG] = SFX_ROAR + 1, [EV_DEATH] = SFX_DEATH + 1, [EV_SHY] = SFX_SHY + 1};
static void one(u32 id, const f32 w[3]) { if (!id) return; if ((id & 0xF800) == 0x4800) voice(id, w); else se(id, w, 0); }
static void snd(u32 ev, const f32 w[3]) {
    const Snd* s = &snd_of[ev]; one(s->id, w); one(s->with, w);
    if (s->own >= 0) sfx_play(s->own, ev == EV_STAR || ev == EV_STARHIT ? MIX_STARS : MIX_OWN); else if (alt[ev] && !banks_here()) sfx_play(alt[ev] - 1u, MIX_OWN);
}
static void snd_head(u32 ev) { f32 w[3]; spot_of(PT_HEAD, w); snd(ev, w); }
static void snd_on(u32 ev, const f32 w[3]) { static f32 p[3]; p[0] = w[0]; p[1] = w[1]; p[2] = w[2]; game_se(snd_of[ev].id, p, 0, game_reverb(ROOM)); }      /* every step while it lasts */
