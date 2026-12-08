/* SPDX-License-Identifier: MPL-2.0
 * ophion_look.h: what he wears and how a blow looks and feels (included by ophion.c): the gold that breaks off, the ice and its cracks, the
 * flash, the spark, the short stop, the shake and the game's own hit sounds, all in the step of the blow. */
static const char* const mat_name[13] = {"skin", "body", "mask", "fin", "fin2", "brass", "mouth", "bits", "eye", "gem", "lamp1", "lamp2", "lamp3"};
static const f32 mat_glow[13] = {.12f, .12f, .15f, .12f, .12f, .15f, .12f, .15f, .6f, .95f, .95f, .95f, .95f};
#define ICE_GLOW .75f
/* ---- the game's own sounds (mDoAud_seStart, mDoAud_monsSeStart): at a place, with the room's echo ---- */
WWHD_GAME_FUNC(0x025E1A40, void, game_se, (u32 id, f32* pos, u32 arg, u32 reverb));
WWHD_GAME_FUNC(0x025E1A7C, void, game_voice, (u32 id, f32* pos, u32 pid, s32 reverb));
WWHD_GAME_FUNC(0x02520540, u32, game_reverb, (s32 room));
static f32 se_at[8][3]; static u32 se_n;      /* the game keeps the pointer while the sound goes */
static void se(u32 id, const f32 w[3], u32 arg) { f32* p = se_at[se_n++ & 7]; p[0] = w[0]; p[1] = w[1]; p[2] = w[2]; game_se(id, p, arg, game_reverb(ROOM)); }
/* his voice is Molgera's and the young ones', a fourth lower: longer and bigger, and not the creature one knows. The game keeps the sound it just began in a
 * slot for each creature (JAIZelBasic::mMonsSe: whose it is, the sound); his own is found there and its pitch set (JAISound::setPitch) */
#define HIS_VOICE 0x4F50u
WWHD_GAME_FUNC(0x0280BD74, void, sound_pitch, (u32 sound, f32 pitch, u32 frames, u32 index)); WWHD_GAME_FUNC(0x0280B68C, void, sound_volume, (u32 sound, f32 volume, u32 frames, u32 index));
static void voice(u32 id, const f32 w[3]) {
    static f32 p[3]; u32 s = WWHD_GAME_DATA(0x101FFC78, u32), i; p[0] = w[0]; p[1] = w[1]; p[2] = w[2]; game_voice(id, p, HIS_VOICE, (s32)game_reverb(ROOM)); if (!s) return;
    for (i = 0; i < 30; ++i) if (*(volatile u32*)(s + 0x1FBC + 8 * i) == HIS_VOICE) { u32 h = *(volatile u32*)(s + 0x1FC0 + 8 * i); if (h) { sound_pitch(h, VOICE_PITCH, 0, 0); if (MIX_VOICE != 1.0f) sound_volume(h, MIX_VOICE, 0, 0); } return; }
}
/* ---- the dress: a key says what is on him now; nothing is touched while it stays the same ---- */
/* how many strikes a round takes */
static u32 rule_a;        /* test option: every strike counts 1. Else the first of an opening counts FIRST, so that one strike per opening still gets on (BOSS.md 6.13) */
#define FIRST (e->phase >= 2 ? 6u : 4u)      /* rounds 2 and 3: 6 of 12, so that a good player needs two openings and one strike each time still two (the counts k1 to k9 and t1: one opening made them 20 and 23 s long, preview1's were 31 to 38 and 55 to 61) */
static const u8 HP_A[5] = {9, 9, 5, 5, 1}, HP_B[5] = {20, 20, 12, 12, 1};
#define HP (rule_a ? HP_A : HP_B)
#define HORN_AT (rule_a ? 5u : 11u)
static void dress(Eel* e, u32 round, u32 ice) {
    static const char* const part[7] = {"hornR", "maskR", "chainLa", "chainR", "mask", "collar", "torn"};
    static const u8 gone[4][7] = {{0, 0, 0, 0, 0, 0, 1}, {0, 0, 0, 0, 0, 0, 1}, {1, 1, 1, 1, 0, 0, 0}, {1, 1, 1, 1, 1, 1, 1}};
    static const char* const iced[3][6] = {{"skin-ice", "body-ice", "mask-ice", "fin-ice", "fin-ice", "brass-ice"}, {"skin-ice2", "body-ice2", "mask-ice", "fin-ice", "fin-ice", "brass-ice"}, {"skin-ice3", "body-ice3", "mask-ice", "fin-ice", "fin-ice", "brass-ice"}};
    static const char* const cracks[4] = {0, "gem-crack1", "gem-crack2", "gem-crack3"};
    static wwhd_bone_pose p[7];
    u32 k, r = round > 3 ? 3 : round, stage = ice > 3 ? 3 : ice, crack = round > 3 ? 3 : e->hits * 4 / (HP[r] + 1u), horn = r == 1 && e->hits >= HORN_AT, want;
    if (crack > 3) crack = 3; if (r == 3 && crack == 0) crack = 1; want = r | stage << 4 | crack << 8 | horn << 12;
    if (e->dress == want) return; e->dress = want;
    for (k = 0; k < 7; ++k) { p[k].bone = wwhd_actor_bone(e->handle, part[k]); p[k].flags = gone[r][k] || (k == 0 && horn) ? WWHD_BONE_SCALE | WWHD_BONE_REPLACE : 0; p[k].weight = 1; p[k].rotation[3] = 1; p[k].scale = 0; }
    if (!wwhd_actor_pose(e->handle, p, 7)) wwhd_log("ophion: the pieces were refused");
    for (k = 0; k < 6; ++k) {
        wwhd_actor_material_glow(e->handle, mat_name[k], stage ? ICE_GLOW : mat_glow[k]);
        if (!stage || !wwhd_actor_material_texture(e->handle, mat_name[k], iced[stage - 1][k])) wwhd_actor_material_texture(e->handle, mat_name[k], stage ? iced[0][k] : k == 0 && r == 3 ? "skin-scar" : 0);
    }
    if (!crack) wwhd_actor_material_texture(e->handle, "gem", 0); else if (!wwhd_actor_material_texture(e->handle, "gem", cracks[crack])) wwhd_actor_material_texture(e->handle, "gem", "gem-crack1");
}
/* ---- the flash of a blow: Ganondorf's and Puppet Ganon's at a light arrow (d_a_gnd.cpp, d_a_bgn_draw.cpp: warm white, up in 10 steps, down in
 * 20) for the great blows; the same, short, for every strike: white at once, gone after 7 steps ---- */
static void flash_apply(Eel* e) {
    f32 k = e->flash > 1 ? 1 : e->flash; u32 i, ice = (e->dress >> 4) & 3;
    if (ice) k *= 0.4f;      /* the ice is nearly white already: so much that Link and the gem stay to be seen */
    for (i = 0; i < 13; ++i) { f32 g = i < 6 && ice ? ICE_GLOW : mat_glow[i]; wwhd_actor_material_glow(e->handle, mat_name[i], g + (3.2f - g) * k); wwhd_actor_material_color(e->handle, mat_name[i], 1 + 1.5f * k, 1 + 1.4f * k, 1 + 1.0f * k); }
}
static void flash_step(Eel* e) {
    if (e->flash <= 0) return;
    if (e->flash_up > 0) { e->flash += 0.1f; if (--e->flash_up <= 0) e->flash = 1; } else e->flash -= e->flash_down;
    if (e->flash < 0) e->flash = 0; flash_apply(e);
}
static void flash_none(Eel* e) { e->flash = 0; e->flash_up = 0; flash_apply(e); }          /* after a load: never tinted */
enum { BLOW_NONE, BLOW_HIT, BLOW_HARD, BLOW_LAST };
WWHD_GAME_FUNC(0x0255F554, void, sword_flush, (f32* pos, s32 kind));
/* in the step of the blow: sound, spark, light, stop, shake and flash. NONE: the sword does nothing there */
static void blow(Eel* e, u32 kind, const f32 w[3]) {
    static f32 at[3], big[3] = {2, 2, 2}; static s16 turn[3]; f32 lk[3] = {w[0], w[1], w[2]}; u32 play = (u32)wwhd_play_get(), c = play ? *(volatile u32*)(play + WWHD_GAME_INFO_OFFSET(0x5AB0)) : 0;
    at[0] = w[0]; at[1] = w[1]; at[2] = w[2]; turn[0] = turn[2] = 0; if (link_xyz(lk)) turn[1] = (s16)(s32)(arctan2(lk[0] - w[0], lk[2] - w[2]) * (32768.0f / PI));
    if (kind == BLOW_NONE) { se(0x2803, w, 0x44); if (c) mood_particle(c, 0, 0x0C, at, turn, 0, 255, 0, -1, 0, 0, 0); hit_stop(1); return; }
    se(kind == BLOW_LAST ? 0x2828 : kind == BLOW_HARD ? 0x2806 : 0x2803, w, kind == BLOW_LAST ? 0 : 0x40);
    if (c) {      /* the game's star where the blade meets him, on Link's side of the gem, so that the gem stays to be seen; the great white flash only with a round's last strike (with every strike it hid Link and the gem) */
        f32 z = kind == BLOW_LAST ? 1.3f : kind == BLOW_HARD ? 0.9f : 0.6f, x = lk[0] - w[0], y = lk[2] - w[2], m = sqrt_f(x * x + y * y) + 1.0f; big[0] = big[1] = big[2] = z; at[0] += x / m * 40.0f; at[2] += y / m * 40.0f;
        /* where the blade meets the gem's crystal the game shows its own mark, so ours comes only when the head was struck beside it */
        if (wwhd_logic_step() - crystal_hit_at > 6) { if (kind == BLOW_LAST) mood_particle(c, 0, 0x10, at, 0, 0, 255, 0, -1, 0, 0, 0); mood_particle(c, 0, 0x0D, at, turn, big, 255, 0, -1, 0, 0, 0); }
    }
    sword_flush(at, 1); hit_stop(kind == BLOW_LAST ? 6 : kind == BLOW_HARD ? 4 : 2); shake(kind == BLOW_LAST ? 8 : kind == BLOW_HARD ? 4 : 3);
    e->flash = kind == BLOW_LAST ? 0.6f : 1.0f; e->flash_up = kind == BLOW_LAST ? 4 : 0; e->flash_down = kind == BLOW_LAST ? 0.05f : kind == BLOW_HARD ? 0.1f : 0.15f; flash_apply(e);
}
